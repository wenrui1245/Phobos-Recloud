#include "Sunlight.h"
#include <Ext/Techno/Body.h>
#include <Ext/Anim/Body.h>
#include <AnimClass.h>
#include <BuildingClass.h>
#include <CCFileClass.h>
#include <CCINIClass.h>
#include <CellClass.h>
#include <FileSystem.h>
#include <GameOptionsClass.h>
#include <MapClass.h>
#include <Surface.h>
#include <TacticalClass.h>
#include <Unsorted.h>
#include <Utilities/Debug.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace
{
	constexpr unsigned Bins=14;
	struct Frame
	{
		unsigned Number{}, Hash{};
		std::vector<byte> Normals, Indices;
		std::vector<unsigned short> Heights,ShadowBottom;
		std::array<std::vector<byte>,Bins> Lit;
		int Phase=-1;
		std::string Resource;
		unsigned Offset{},Encoding{},Pins{};
		unsigned long long LastUse{};
		bool Failed=false;
		SHPFrame SourceFrame{};
	};
	struct Material
	{
		unsigned W{},H{}; float Maximum{};
		std::vector<Frame> Frames;
		std::map<std::pair<SHPStruct*,int>,bool> Matches;
	};
	struct Setting { std::string File="auto"; bool Enabled=true; bool BodyProbed=false; bool HasBody=false; };
	struct Part { Material* Data{}; Frame* Pixels{}; Point2D WorldAnchor{}; CoordStruct Position{}; int Seen=-1; };
	struct DrawState
	{
		int Phase=-1, ShadowPhase=-1, ShadowFrame=-1;
		RectangleStruct WorldBounds{};
		CoordStruct ShadowPosition{};
		Point2D ShadowAnchor{};
		std::vector<byte> ShadowImage;
		std::map<AnimClass*,Part> Components;
		float Maximum=512;
		bool ShadowReady=false;
		Material* ShadowData{};
		Frame* ShadowPixels{};
		Material* BaseData{};
		Frame* BasePixels{};
		int BasePhase=-1;
		CoordStruct BasePosition{};
		Point2D BaseAnchor{};
		std::vector<byte> BaseImage;
	};
	struct BodyContext
	{
		TechnoClass* Object;SHPStruct* Image;Material* Data;Frame* Pixels;int Number;
		Point2D Anchor{};bool MainSeen=false;
	};
	BodyContext* CurrentBody=nullptr;
	bool InBodyNative=false;
	std::map<TechnoTypeClass*,Setting> Settings;
	std::map<std::string,std::unique_ptr<Material>> Materials;
	std::map<Frame*,Material*> ResidentFrames;
	std::map<Frame*,unsigned long long> LitFrames;
	size_t LitBytes=0;
	unsigned long long LitAccess=0;
	size_t ResidentBytes=0;
	unsigned long long FrameAccess=0;
	std::map<TechnoClass*,DrawState> States;
	bool Initialized=false,Enabled=false,InSunlightDraw=false,UseTestDirectory=true;
	AnimClass* CurrentAnimation=nullptr;
	std::vector<AnimClass*> AnimationScopes;
	std::map<AnimTypeClass*,Setting> AnimationSettings;
	std::map<AnimClass*,TechnoClass*> AnimationOwners;
	int Cycle=3600,Steps=72;
	double Elevation=45.0;
	TechnoClass* LightingObject=nullptr;
	double Gain=1;
	unsigned Reports=0,MissingReports=0,ResourceReports=0,ShadowSkipReports=0;
	using BeginTiming=bool(__cdecl*)(unsigned);
	using EndTiming=void(__cdecl*)();
	BeginTiming BeginScope=nullptr;EndTiming EndScope=nullptr;
	struct Timing
	{
		bool Active;
		explicit Timing(unsigned stage):Active(BeginScope&&EndScope&&BeginScope(stage)){}
		~Timing(){if(Active)EndScope();}
		Timing(const Timing&)=delete;Timing& operator=(const Timing&)=delete;
	};
	void Log(const char* state,const char* reason,TechnoClass* object=nullptr,int frame=-1)
	{
		if(Reports++>=48)return;
		Debug::Log("Sunlight: revision=6 state=%s reason=%s unit=%u frame=%d pid=%lu tick=%lu\n",
			state,reason,object?object->UniqueID:0,frame,GetCurrentProcessId(),GetTickCount());
	}
	Setting& Of(TechnoClass* object)
	{
		auto* type=object->GetTechnoType();
		auto [it,added]=Settings.try_emplace(type);
		if(added)
		{
			char name[256]{};
			CCINIClass::INI_Art.ReadString(type->ImageFile,"Sunlight.Material","auto",name,sizeof(name));
			it->second.File=name;
			it->second.Enabled=CCINIClass::INI_Art.ReadBool(type->ImageFile,"Sunlight.Enabled",true);
		}
		return it->second;
	}
	bool Eligible(TechnoClass* object)
	{
		return Enabled && object && object->WhatAmI()==AbstractType::Building && Of(object).Enabled && !Of(object).File.empty();
	}
	int Phase() { return (unsigned(Unsorted::CurrentFrame)%unsigned(Cycle))*unsigned(Steps)/unsigned(Cycle); }
	std::array<double,3> Light(int phase)
	{
		const double a=phase*6.283185307179586/Steps,e=Elevation*0.0174532925199433;
		return {std::cos(a)*std::cos(e),std::sin(a)*std::cos(e),std::sin(e)};
	}
	std::vector<byte> Shape(unsigned w,unsigned h,const std::vector<byte>& pixels,int left=0,int top=0,bool shadow=false,unsigned canvasW=0,unsigned canvasH=0,bool compressed=false,const ColorStruct* color=nullptr,unsigned sourceFlags=0)
	{
		const unsigned header=shadow?56:32;
		std::vector<byte> payload;
		if(compressed)
		{
			for(unsigned y=0;y<h;++y)
			{
				const auto row=payload.size();payload.resize(row+2);
				for(unsigned x=0;x<w;)
				{
					const byte value=pixels[size_t(y)*w+x];
					if(value){payload.push_back(value);++x;}
					else
					{
						unsigned length=1;while(length<255&&x+length<w&&!pixels[size_t(y)*w+x+length])++length;
						payload.push_back(0);payload.push_back(byte(length));x+=length;
					}
				}
				const auto length=unsigned(payload.size()-row);payload[row]=byte(length);payload[row+1]=byte(length>>8);
			}
		}
		std::vector<byte> bytes(header+(compressed?payload.size():pixels.size()),0);
		auto* shp=reinterpret_cast<SHPFile*>(bytes.data());
		shp->Width=short(canvasW?canvasW:w);shp->Height=short(canvasH?canvasH:h);shp->Frames=shadow?2:1;
		auto& frame=const_cast<SHPFrame&>(shp->GetFrameHeader(shadow?1:0));
		frame.Left=short(left);frame.Top=short(top);frame.Width=short(w);frame.Height=short(h);frame.Offset=header;
		frame.Flags=(sourceFlags&~2u)|(compressed?2:0);if(color)frame.Color=*color;
		if(compressed)std::memcpy(bytes.data()+header,payload.data(),payload.size());
		else std::memcpy(bytes.data()+header,pixels.data(),pixels.size());
		return bytes;
	}
	enum class ResourceRead {Missing,Ready,Failed};
	ResourceRead ReadMaterialBytes(const char* request,const char* logical,const char* provider,std::vector<byte>& data)
	{
		Timing timing(0);
		// CCFile's existing virtual API owns source selection, size, read cursor
		// and close. Telescope's HPK provider chains onto this same API.
		CCFileClass file(request);
		if(!file.Exists())return ResourceRead::Missing;
		ResourceRead status=ResourceRead::Failed;
		if(file.Open(FileAccessMode::Read))
		{
			const int size=file.GetFileSize();
			if(size>=20 && size<=64*1024*1024)
			{
				data.resize(size);
				if(file.ReadBytes(data.data(),size)==size)status=ResourceRead::Ready;
			}
			file.Close();
		}
		if(ResourceReports++<48)Debug::Log("Sunlight: revision=6 resource=%s source=%s state=%s bytes=%u pid=%lu tick=%lu\n",
			logical,provider,status==ResourceRead::Ready?"read":"failed",unsigned(data.size()),GetCurrentProcessId(),GetTickCount());
		return status;
	}
	ResourceRead ReadResource(const std::string& name,std::vector<byte>& data)
	{
		auto status=ResourceRead::Missing;
		const auto slash=name.find_last_of("/\\");
		const auto label=name.substr(slash==std::string::npos?0:slash+1);
		if(UseTestDirectory)
		{
			// Temporary loose-file override: keep EXE anchoring and never log paths.
			char executable[MAX_PATH]{};
			if(GetModuleFileNameA(nullptr,executable,MAX_PATH))
			{
				std::string path=executable;const auto end=path.find_last_of("/\\");
				if(end!=std::string::npos)
				{
					path.resize(end+1);path+=name;
					status=ReadMaterialBytes(path.c_str(),label.c_str(),"test-directory",data);
				}
			}
		}
		if(status==ResourceRead::Missing)
		{
			// Auto binds archive entries by basename: GTPOWR.sun, not a private
			// disk path. Explicit custom subpaths keep their logical identity.
			const bool automaticPrefix=name.size()>8 && !_strnicmp(name.c_str(),"Sunlight",8)
				&& (name[8]=='/' || name[8]=='\\');
			const auto logical=automaticPrefix?name.substr(9):name;
			status=ReadMaterialBytes(logical.c_str(),label.c_str(),"engine-resource",data);
		}
		// A present but invalid test override is not silently replaced by an
		// unrelated lower-priority provider. The native drawing fallback remains.
		return status;
	}
	std::unique_ptr<Material> ReadMaterial(const std::string& name)
	{
		std::vector<byte> data;
		if(ReadResource(name,data)!=ResourceRead::Ready)return {};
		unsigned at=0;
		auto take=[&](void* out,unsigned n){if(at>data.size()||n>data.size()-at)return false;std::memcpy(out,data.data()+at,n);at+=n;return true;};
		char magic[4];unsigned short version,w,h,count;float max;unsigned flags;
		if(!take(magic,4)||std::memcmp(magic,"KSUN",4)||!take(&version,2)||(version<1 || version>3)||!take(&w,2)||!take(&h,2)
			||!take(&count,2)||!take(&max,4)||!take(&flags,4)||flags||!w||!h||w>2048||h>2048||!count
			||!std::isfinite(max)||max<=0||max>4096 || data.size()!=20ull+static_cast<unsigned long long>(count)*(version==3?40:8ull+static_cast<unsigned long long>(w)*h*(version==2?8:6)))return {};
		auto material=std::make_unique<Material>();material->W=w;material->H=h;material->Maximum=max;
		material->Frames.reserve(count);
		for(unsigned i=0;i<count;++i)
		{
			Frame frame;const unsigned n=w*h;
			if(!take(&frame.Number,4)||!take(&frame.Hash,4))return {};
			if(std::any_of(material->Frames.begin(),material->Frames.end(),[&](const Frame& f){return f.Number==frame.Number;}))return {};
			if(version==3)
			{
				char resource[32]{};
				if(!take(resource,32)||resource[29]||resource[0]!='S'||std::memcmp(resource+25,".suf",4))return {};
				for(unsigned c=1;c<25;++c)if(!((resource[c]>='0'&&resource[c]<='9')||(resource[c]>='a'&&resource[c]<='f')))return {};
				const auto slash=name.find_last_of("/\\");
				frame.Resource=(slash==std::string::npos?std::string():name.substr(0,slash+1))+resource;
			}
			else
			{
				frame.Resource=name;frame.Offset=at;frame.Encoding=version;
				at+=n*(version==2?8:6);
			}
			material->Frames.push_back(std::move(frame));
		}
		return material;
	}
	size_t FrameBytes(const Frame& f)
	{
		return f.Normals.size()+f.Indices.size()+2*(f.Heights.size()+f.ShadowBottom.size());
	}
	void DropLighting(Frame& frame)
	{
		for(auto& image:frame.Lit){LitBytes-=image.size();std::vector<byte>().swap(image);}
		LitFrames.erase(&frame);frame.Phase=-1;
	}
	void TrimLighting(Frame& keep)
	{
		while(LitBytes>32*1024*1024)
		{
			Frame* oldest=nullptr;unsigned long long age=0;
			for(auto [frame,use]:LitFrames)if(frame!=&keep&&!frame->Pins&&(!oldest||use<age)){oldest=frame;age=use;}
			if(!oldest)break;
			DropLighting(*oldest);
		}
	}
	void TrimFrames(size_t incoming,Frame* keep)
	{
		// Metadata and observed component pointers remain stable. Evict only
		// pixel buffers; a later component projection reloads its exact frame.
		while(ResidentBytes+incoming>128*1024*1024)
		{
			Frame* oldest=nullptr;
			for(auto& [f,owner]:ResidentFrames)if(f!=keep && !f->Pins && (!oldest||f->LastUse<oldest->LastUse))oldest=f;
			if(!oldest)break;
			ResidentBytes-=FrameBytes(*oldest);ResidentFrames.erase(oldest);
			std::vector<byte>().swap(oldest->Normals);std::vector<byte>().swap(oldest->Indices);
			std::vector<unsigned short>().swap(oldest->Heights);std::vector<unsigned short>().swap(oldest->ShadowBottom);
			DropLighting(*oldest);
		}
	}
	bool EnsureFrame(Material& material,Frame& frame)
	{
		frame.LastUse=++FrameAccess;
		if(!frame.Indices.empty())return true;
		if(frame.Failed)return false;
		std::vector<byte> data;
		if(ReadResource(frame.Resource,data)!=ResourceRead::Ready){frame.Failed=true;Log("blocked","frame-resource-unavailable",nullptr,int(frame.Number));return false;}
		char magic[4];unsigned short version,w,h,count;float maximum;unsigned flags;
		if(data.size()<28){frame.Failed=true;return false;}
		std::memcpy(magic,data.data(),4);std::memcpy(&version,data.data()+4,2);std::memcpy(&w,data.data()+6,2);std::memcpy(&h,data.data()+8,2);
		std::memcpy(&count,data.data()+10,2);std::memcpy(&maximum,data.data()+12,4);std::memcpy(&flags,data.data()+16,4);
		const size_t n=size_t(material.W)*material.H;
		const unsigned offset=frame.Encoding?frame.Offset:28;
		unsigned number,hash;
		if(offset<28||offset>data.size()){frame.Failed=true;return false;}
		std::memcpy(&number,data.data()+offset-8,4);std::memcpy(&hash,data.data()+offset-4,4);
		if(std::memcmp(magic,"KSUN",4)||(version!=1&&version!=2)||flags||w!=material.W||h!=material.H||maximum!=material.Maximum
			||(!frame.Encoding&&count!=1)||(frame.Encoding&&version!=frame.Encoding)||number!=frame.Number||hash!=frame.Hash
			||data.size()!=20ull+static_cast<unsigned long long>(count)*(8+static_cast<unsigned long long>(n)*(version==2?8:6))||data.size()-offset<n*(version==2?8:6))
		{frame.Failed=true;Log("blocked","frame-header-mismatch",nullptr,int(frame.Number));return false;}
		TrimFrames(n*(version==2?8:6),&frame);
		auto p=data.data()+offset;
		frame.Normals.assign(p,p+n*3);p+=n*3;
		frame.Heights.resize(n);std::memcpy(frame.Heights.data(),p,n*2);p+=n*2;
		if(version==2){frame.ShadowBottom.resize(n);std::memcpy(frame.ShadowBottom.data(),p,n*2);p+=n*2;}
		frame.Indices.assign(p,p+n);
		unsigned computed=2166136261u;for(byte value:frame.Indices)computed=(computed^value)*16777619u;
		bool valid=computed==frame.Hash;
		if(version==2)for(size_t i=0;i<n;++i)if(frame.ShadowBottom[i]>frame.Heights[i]){valid=false;break;}
		if(!valid)
		{
			std::vector<byte>().swap(frame.Normals);std::vector<byte>().swap(frame.Indices);
			std::vector<unsigned short>().swap(frame.Heights);std::vector<unsigned short>().swap(frame.ShadowBottom);frame.Failed=true;
			Log("blocked","frame-pixels-invalid",nullptr,int(frame.Number));return false;
		}
		ResidentFrames.emplace(&frame,&material);ResidentBytes+=FrameBytes(frame);
		return true;
	}
	struct FramePin
	{
		Frame& Value;
		explicit FramePin(Frame& value):Value(value){++Value.Pins;}
		~FramePin(){--Value.Pins;}
		FramePin(const FramePin&)=delete;
		FramePin& operator=(const FramePin&)=delete;
	};
	Material* Resolve(TechnoClass* object,SHPStruct* image,const std::string& configured="auto")
	{
		std::string name=configured;
		if(!_stricmp(name.c_str(),"auto"))
		{
			auto* ref=image->AsReference();
			if(!ref||!ref->Filename)return nullptr;
			name=ref->Filename;auto slash=name.find_last_of("/\\");if(slash!=std::string::npos)name.erase(0,slash+1);
			auto dot=name.find_last_of('.');if(dot!=std::string::npos)name.resize(dot);
			name="Sunlight/"+name+".sun";
		}
		auto [it,added]=Materials.try_emplace(name);
		if(added)
		{
			it->second=ReadMaterial(name);
			if(!it->second && MissingReports++<16)Debug::Log("Sunlight: state=inactive reason=no-matching-material image=%s pid=%lu tick=%lu\n",name.substr(name.find_last_of("/\\")+1).c_str(),GetCurrentProcessId(),GetTickCount());
			if(it->second)Log("ready","material-loaded",object);
			if(it->second && Reports<48)Debug::Log("Sunlight: material=%s status=%s\n",name.substr(name.find_last_of("/\\")+1).c_str(),it->second?"loaded":"unavailable");
		}
		return it->second.get();
	}
	bool Match(Material& material,Frame& frame,SHPStruct* image,int number)
	{
		const auto key=std::make_pair(image,number);
		if(auto it=material.Matches.find(key);it!=material.Matches.end())return it->second;
		bool valid=false;auto* file=image->GetData();
		if(file && unsigned(file->Width)==material.W && unsigned(file->Height)==material.H && number>=0 && number<file->Frames)
		{
			const auto& h=file->GetFrameHeader(number);
			if(h.Left>=0 && h.Top>=0 && h.Width>0 && h.Height>0 && h.Left+h.Width<=file->Width && h.Top+h.Height<=file->Height && h.Offset>0)
			{
				std::vector<byte> pixels(size_t(material.W)*material.H,0);
				const byte* row=reinterpret_cast<const byte*>(file)+h.Offset;
				bool ok=true;
				for(int y=0;y<h.Height && ok;++y)
				{
					if(!(h.Flags&2)){std::memcpy(pixels.data()+size_t(y+h.Top)*material.W+h.Left,row,h.Width);row+=h.Width;continue;}
					unsigned bytes=row[0]|unsigned(row[1])<<8;
					if(bytes<3||bytes>unsigned(h.Width*2+2)){ok=false;break;}
					const byte* end=row+bytes;row+=2;unsigned x=0;
					while(row<end && x<unsigned(h.Width))
					{
						byte value=*row++;
						if(value)pixels[size_t(y+h.Top)*material.W+h.Left+x++]=value;
						else{if(row==end||!*row){ok=false;break;}x+=*row++;}
					}
					if(x<unsigned(h.Width))ok=false;row=end;
				}
				valid=ok && pixels==frame.Indices;
			}
		}
		material.Matches.emplace(key,valid);return valid;
	}
	void BuildLighting(Material& material,Frame& frame,int phase,const SHPFrame& source)
	{
		LitFrames[&frame]=++LitAccess;
		if(frame.Phase==phase&&!std::memcmp(&frame.SourceFrame,&source,16))return;
		Timing timing(1);
		DropLighting(frame);LitFrames[&frame]=LitAccess;
		frame.SourceFrame=source;
		const auto l=Light(phase);
		struct Bounds {unsigned Left,Top,Right=0,Bottom=0;bool Used=false;};
		std::array<Bounds,Bins> bounds;for(auto& b:bounds){b.Left=material.W;b.Top=material.H;}
		std::vector<byte> bins(frame.Indices.size(),255);
		const double refLength=std::sqrt(.45*.45+.35*.35+.82*.82);
		for(size_t i=0;i<frame.Indices.size();++i)
		{
			if(!frame.Indices[i])continue;
			double x=frame.Normals[i*3]/127.5-1,y=frame.Normals[i*3+1]/127.5-1,z=frame.Normals[i*3+2]/127.5-1;
			const double n=std::sqrt(x*x+y*y+z*z);if(n>0){x/=n;y/=n;z/=n;}
			const double current=std::max(0.,x*l[0]+y*l[1]+z*l[2]);
			const double reference=std::max(0.,(-.45*x-.35*y+.82*z)/refLength);
			const double gain=std::clamp((.55+.65*current)/(.55+.65*reference),.45,1.7);
			const int bin=std::clamp(int(std::lround((gain-.4)*10)),0,int(Bins)-1);
			bins[i]=byte(bin);
			auto& b=bounds[bin];const unsigned px=unsigned(i%material.W),py=unsigned(i/material.W);
			b.Left=std::min(b.Left,px);b.Top=std::min(b.Top,py);b.Right=std::max(b.Right,px);b.Bottom=std::max(b.Bottom,py);b.Used=true;
		}
		// Preserve the entire native frame rectangle as well as its canvas.
		// Independent per-bin crops change native depth gradients/dither parity.
		for(unsigned i=0;i<Bins;++i)
		{
			const auto& b=bounds[i];
			if(!b.Used){std::vector<byte>().swap(frame.Lit[i]);continue;}
			// Keep the native frame rectangle and encoding. RLE row parity and
			// bottom-aligned Z gradients depend on these, even for zero pixels.
			const unsigned w=source.Width,h=source.Height;
			std::vector<byte> pixels(size_t(w)*h,0);
			for(unsigned y=unsigned(source.Top);y<unsigned(source.Top)+h;++y)for(unsigned x=unsigned(source.Left);x<unsigned(source.Left)+w;++x)
			{
				const size_t pixel=size_t(y)*material.W+x;
				if(bins[pixel]==i)pixels[size_t(y-source.Top)*w+x-source.Left]=frame.Indices[pixel];
			}
			frame.Lit[i]=Shape(w,h,pixels,source.Left,source.Top,false,material.W,material.H,(source.Flags&2)!=0,&source.Color,source.Flags);
			LitBytes+=frame.Lit[i].size();
		}
		frame.Phase=phase;
		TrimLighting(frame);
	}
	void Dirty(const RectangleStruct& world)
	{
		if(!TacticalClass::Instance)return;
		auto r=world;r.X-=TacticalClass::Instance->TacticalPos.X;r.Y-=TacticalClass::Instance->TacticalPos.Y;
		if(r.Width>0 && r.Height>0)TacticalClass::Instance->RegisterDirtyArea(r,true);
	}

	using DrawFn=void(__thiscall*)(TechnoClass*,SHPStruct*,int,Point2D*,RectangleStruct*,DWORD,DWORD,DWORD,ZGradient,DWORD,int,DWORD,DWORD,DWORD,DWORD,DWORD,DWORD);
	struct Arguments
	{
		std::array<DWORD,16> A;
		void Call(TechnoClass* object,SHPStruct* shape,int frame) const
		{
			reinterpret_cast<DrawFn>(0x705E00)(object,shape,frame,reinterpret_cast<Point2D*>(A[2]),reinterpret_cast<RectangleStruct*>(A[3]),
				A[4],A[5],A[6],static_cast<ZGradient>(A[7]),A[8],int(A[9]),A[10],A[11],A[12],A[13],A[14],A[15]);
		}
	};
	std::vector<byte> Shadow(const CoordStruct& base,Material& material,Frame& frame,const Point2D& anchor,int phase)
	{
		Timing timing(2);
		const auto light=Light(phase);const double kz=TacticalClass::AdjustForZ(4096)/4096.;
		const double du=-(light[0]-light[1])*30/(256*light[2]),dv=-(light[0]+light[1])*15/(256*light[2]);
		const int pad=int(std::ceil(material.Maximum*(std::abs(du)+std::abs(dv)+kz)))+8;
		const int w=int(material.W)+pad*2,h=int(material.H)+pad*2;
		if(w>32767||h>32767)return {};
		const bool compact=w>2048||h>2048;
		int left=0,top=0,right=w-1,bottom=h-1;
		if(compact)
		{
			left=w;top=h;right=bottom=-1;
			for(unsigned y=0;y<material.H;++y)for(unsigned x=0;x<material.W;++x)
			{
				const size_t i=size_t(y)*material.W+x;
				if(!frame.Indices[i])continue;
				const double height=frame.Heights[i]*(material.Maximum/65535.);
				if(height<8)continue;
				const double lower=frame.ShadowBottom.empty()?0:frame.ShadowBottom[i]*(material.Maximum/65535.);
				for(double z:{lower,height})
				{
					const int dx=int(std::lround(x+z*du))+pad,dy=int(std::lround(y+height*kz+z*dv))+pad;
					left=std::min(left,dx);right=std::max(right,dx);top=std::min(top,dy);bottom=std::max(bottom,dy);
				}
			}
			left=std::max(left,0);top=std::max(top,0);right=std::min(right,w-1);bottom=std::min(bottom,h-1);
		}
		const int pw=right-left+1,ph=bottom-top+1;
		if(pw<=0||ph<=0)return {};
		if(pw>2048||ph>2048){Log("partial","occupied-shadow-plane-too-large");return {};}
		std::vector<byte> plane(size_t(pw)*ph,0),mask(compact?0:size_t(w)*h,0);
		// First union all projected columns on the base plane. Terrain receives
		// one query per occupied output pixel rather than per overlapping column.
		for(unsigned y=0;y<material.H;++y)for(unsigned x=0;x<material.W;++x)
		{
			const size_t i=size_t(y)*material.W+x;if(!frame.Indices[i]||!frame.Heights[i])continue;
			const double height=frame.Heights[i]*(material.Maximum/65535.);
			if(height<8)continue;
			const double lower=frame.ShadowBottom.empty()?0:frame.ShadowBottom[i]*(material.Maximum/65535.);
			const int count=std::max(1,int(std::ceil((height-lower)*std::max(std::abs(du),std::abs(dv))*2)));
			for(int step=0;step<=count;++step)
			{
				const double z=lower+(height-lower)*step/count;
				const int dx=int(std::lround(x+z*du))+pad;
				const int dy=int(std::lround(y+height*kz+z*dv))+pad;
				if(dx>=left&&dy>=top&&dx<=right&&dy<=bottom)plane[size_t(dy-top)*pw+dx-left]=1;
			}
		}
		const auto camera=TacticalClass::Instance->TacticalPos;
		struct Floor {CellClass* Cell{};int Height{};bool Flat=false;};
		std::map<std::pair<int,int>,Floor> cells;
		std::vector<Point2D> received;
		int minX=w,minY=h,maxX=-1,maxY=-1;
		for(int y=0;y<ph;++y)for(int x=0;x<pw;++x)
		{
			if(!plane[size_t(y)*pw+x])continue;
			const int px=x+left,py=y+top;
			const double u=anchor.X-material.W/2.+px-pad-DSurface::ViewBounds.X+camera.X;
			const double v=anchor.Y-material.H/2.+py-pad-DSurface::ViewBounds.Y+camera.Y+TacticalClass::AdjustForZ(base.Z);
			const int wx=int(std::lround((u/(30./256)+v/(15./256))*.5));
			const int wy=int(std::lround((v/(15./256)-u/(30./256))*.5));
			const auto cellKey=std::make_pair(wx/256,wy/256);
			auto [it,inserted]=cells.try_emplace(cellKey);
			if(inserted)
			{
				const CellStruct at{short(cellKey.first),short(cellKey.second)};
				it->second.Cell=MapClass::Instance.TryGetCellAt(at);
				if(it->second.Cell && it->second.Cell->MapCoords!=at)it->second.Cell=nullptr;
				if(it->second.Cell&&it->second.Cell->SlopeIndex==0)
				{
					// Native47BAB5..47BAC1 skips all subcoordinate arithmetic
					// for slope0. Reuse that native result only within this mask.
					it->second.Height=it->second.Cell->GetFloorHeight({wx,wy});it->second.Flat=true;
				}
			}
			if(!it->second.Cell)continue;
			const int floor=it->second.Flat?it->second.Height:it->second.Cell->GetFloorHeight({wx,wy});
			const int dy=py-TacticalClass::AdjustForZ(floor-base.Z);
			if(dy>=0&&dy<h)
			{
				if(!compact)mask[size_t(dy)*w+px]=1;
				else
				{
					received.push_back({px,dy});minX=std::min(minX,px);minY=std::min(minY,dy);maxX=std::max(maxX,px);maxY=std::max(maxY,dy);
				}
			}
		}
		if(compact)
		{
			if(received.empty())return {};
			const int cw=maxX-minX+1,ch=maxY-minY+1;
			if(cw>2048||ch>2048){Log("partial","received-shadow-too-large");return {};}
			mask.assign(size_t(cw)*ch,0);
			for(const auto& p:received)mask[size_t(p.Y-minY)*cw+p.X-minX]=1;
			return Shape(cw,ch,mask,minX,minY,true,w,h);
		}
		// Canvas dimensions change but anchor must remain the original center.
		return Shape(w,h,mask,0,0,true);
	}
	std::vector<byte> CombinedShadow(TechnoClass* object,Material& material,Frame& frame,const Point2D& anchor,int phase)
	{
		Timing timing(3);
		struct Piece { const std::vector<byte>* Image; Point2D Offset; };
		std::vector<Piece> pieces;
		int halfW=0,halfH=0;bool cropped=false;
		auto& state=States[object];
		const auto camera=TacticalClass::Instance->TacticalPos;
		const auto position=object->GetRenderCoords();
		const Point2D worldAnchor{anchor.X+camera.X,anchor.Y+camera.Y};
		if(state.BaseData!=&material||state.BasePixels!=&frame||state.BasePhase!=phase||state.BasePosition!=position||state.BaseAnchor!=worldAnchor)
		{
			state.BaseImage=Shadow(position,material,frame,anchor,phase);
			state.BaseData=&material;state.BasePixels=&frame;state.BasePhase=phase;state.BasePosition=position;state.BaseAnchor=worldAnchor;
		}
		pieces.push_back({&state.BaseImage,{0,0}});
		std::vector<std::vector<byte>> partImages;partImages.reserve(state.Components.size());
		for(const auto& [animation,part]:state.Components)
		{
			// Only components actually drawn in this/preceding logic frame are
			// included. Hidden/powered-off animations cannot leave ghost shadows.
			if(part.Seen<int(Unsorted::CurrentFrame)-1)continue;
			Point2D at{part.WorldAnchor.X-camera.X,part.WorldAnchor.Y-camera.Y};
			if(!EnsureFrame(*part.Data,*part.Pixels))continue;
			FramePin pin(*part.Pixels);
			partImages.push_back(Shadow(part.Position,*part.Data,*part.Pixels,at,phase));
			pieces.push_back({&partImages.back(),{at.X-anchor.X,at.Y-anchor.Y}});
		}
		for(auto& p:pieces)if(!p.Image->empty())
		{
			auto* f=reinterpret_cast<const SHPFile*>(p.Image->data());
			const auto& fh=f->GetFrameHeader(1);
			cropped=cropped||fh.Left||fh.Top||fh.Width!=f->Width||fh.Height!=f->Height;
			halfW=std::max(halfW,int(f->Width)/2+std::abs(p.Offset.X)+1);
			halfH=std::max(halfH,int(f->Height)/2+std::abs(p.Offset.Y)+1);
		}
		if(!halfW||!halfH)return {};
		if(cropped||halfW>1024||halfH>1024)
		{
			int left=32767,top=32767,right=-32767,bottom=-32767;
			for(const auto& p:pieces)if(!p.Image->empty())
			{
				const auto* f=reinterpret_cast<const SHPFile*>(p.Image->data());const auto& fh=f->GetFrameHeader(1);
				const int x=p.Offset.X-f->Width/2+fh.Left,y=p.Offset.Y-f->Height/2+fh.Top;
				left=std::min(left,x);top=std::min(top,y);right=std::max(right,x+fh.Width);bottom=std::max(bottom,y+fh.Height);
			}
			const int cw=right-left,ch=bottom-top;
			if(cw<=0||ch<=0||cw>2048||ch>2048){Log("partial","combined-shadow-too-large");return {};}
			halfW=std::max(std::abs(left),std::abs(right))+1;halfH=std::max(std::abs(top),std::abs(bottom))+1;
			if(halfW>16383||halfH>16383)return {};
			std::vector<byte> mask(size_t(cw)*ch,0);
			for(const auto& p:pieces)if(!p.Image->empty())
			{
				const auto* f=reinterpret_cast<const SHPFile*>(p.Image->data());const auto& fh=f->GetFrameHeader(1);
				const byte* pixels=p.Image->data()+fh.Offset;
				const int dx=p.Offset.X-f->Width/2+fh.Left-left,dy=p.Offset.Y-f->Height/2+fh.Top-top;
				for(int y=0;y<fh.Height;++y)for(int x=0;x<fh.Width;++x)
					if(pixels[size_t(y)*fh.Width+x])mask[size_t(y+dy)*cw+x+dx]=1;
			}
			return Shape(cw,ch,mask,halfW+left,halfH+top,true,halfW*2,halfH*2,true);
		}
		const int w=halfW*2,h=halfH*2;
		std::vector<byte> mask(size_t(w)*h,0);
		for(auto& p:pieces)if(!p.Image->empty())
		{
			auto* f=reinterpret_cast<const SHPFile*>(p.Image->data());
			const auto& fh=f->GetFrameHeader(1);
			const byte* pixels=p.Image->data()+fh.Offset;
			const int dx=halfW-f->Width/2+p.Offset.X,dy=halfH-f->Height/2+p.Offset.Y;
			for(int y=0;y<f->Height;++y)for(int x=0;x<f->Width;++x)
				if(pixels[size_t(y)*f->Width+x])mask[size_t(y+dy)*w+x+dx]=1;
		}
		// Boolean union is blitted once through the native shadow path.
		return Shape(w,h,mask,0,0,true,0,0,true);
	}
	struct NativeBlit
	{
		Surface* SurfacePtr;ConvertClass* Palette;
		std::array<DWORD,14> A;
		explicit NativeBlit(REGISTERS* r):SurfacePtr(r->ECX<Surface*>()),Palette(r->EDX<ConvertClass*>())
		{for(unsigned i=0;i<14;++i)A[i]=r->Stack<DWORD>(4+i*4);}
		void Call(SHPStruct* image,int number,int intensity,const Point2D* point=nullptr) const
		{
			CC_Draw_Shape(SurfacePtr,Palette,image,number,point?point:reinterpret_cast<const Point2D*>(A[2]),
				reinterpret_cast<const RectangleStruct*>(A[3]),BlitterFlags(A[4]),int(A[5]),int(A[6]),ZGradient(A[7]),intensity,
				int(A[9]),reinterpret_cast<SHPStruct*>(A[10]),int(A[11]),int(A[12]),int(A[13]));
		}
	};
	bool RenderBodyBlit(REGISTERS* r)
	{
		if(InSunlightDraw||!CurrentBody)return false;
		const DWORD caller=r->Stack<DWORD>(0);
		// Verified native DrawShape main branches and their common shadow call.
		if(caller!=0x70645D&&caller!=0x706532&&caller!=0x706602)return false;
		auto& body=*CurrentBody;NativeBlit draw(r);
		auto* source=reinterpret_cast<SHPStruct*>(draw.A[0]);
		auto* file=body.Image->GetData();
		if(!file||(source!=body.Image&&source!=reinterpret_cast<SHPStruct*>(file)))return false;
		const int number=int(draw.A[1]);
		auto& state=States[body.Object];
		const int phase=Phase();
		if(draw.A[4]&unsigned(BlitterFlags::Darken))
		{
			if(!body.MainSeen||number!=body.Number+file->Frames/2||body.Object->GetTechnoType()->NoShadow)return false;
			const auto position=body.Object->GetRenderCoords();const auto camera=TacticalClass::Instance->TacticalPos;
			const Point2D world{body.Anchor.X+camera.X,body.Anchor.Y+camera.Y};
			if(state.ShadowPhase!=phase||state.ShadowData!=body.Data||state.ShadowPixels!=body.Pixels||state.ShadowPosition!=position||state.ShadowAnchor!=world)
			{
				state.ShadowImage=CombinedShadow(body.Object,*body.Data,*body.Pixels,body.Anchor,phase);
				state.ShadowPhase=phase;state.ShadowFrame=body.Number;state.ShadowData=body.Data;state.ShadowPixels=body.Pixels;
				state.ShadowPosition=position;state.ShadowAnchor=world;
			}
			state.ShadowReady=!state.ShadowImage.empty();
			if(!state.ShadowReady)return false;
			InSunlightDraw=true;draw.Call(reinterpret_cast<SHPStruct*>(state.ShadowImage.data()),1,int(draw.A[8]),&body.Anchor);InSunlightDraw=false;
			return true;
		}
		if(number!=body.Number)return false;
		body.Anchor=*reinterpret_cast<Point2D*>(draw.A[2]);body.MainSeen=true;
		BuildLighting(*body.Data,*body.Pixels,phase,file->GetFrameHeader(number));
		state.Maximum=std::max(state.Maximum,body.Data->Maximum);
		InSunlightDraw=true;
		for(unsigned i=0;i<Bins;++i)if(!body.Pixels->Lit[i].empty())
			draw.Call(reinterpret_cast<SHPStruct*>(body.Pixels->Lit[i].data()),0,int(std::clamp(std::lround(int(draw.A[8])*(.4+i*.1)),0l,2000l)));
		InSunlightDraw=false;
		Log("drawn","native-final-body-blit",body.Object,number);return true;
	}
	Setting& Of(AnimClass* animation)
	{
		auto [it,added]=AnimationSettings.try_emplace(animation->Type);
		if(added)
		{
			char file[256]{};
			CCINIClass::INI_Art.ReadString(animation->Type->ID,"Sunlight.Material","auto",file,sizeof(file));
			it->second.File=file;
			it->second.Enabled=CCINIClass::INI_Art.ReadBool(animation->Type->ID,"Sunlight.Enabled",!animation->Type->UseNormalLight);
		}
		return it->second;
	}
	bool RenderAnimation(REGISTERS* r)
	{
		if(InSunlightDraw||!CurrentAnimation)return false;
		const DWORD caller=r->Stack<DWORD>(0);
		// Scope only the native main/tiled image draw, never extra/shadow/UI draws.
		if(caller!=0x42382C && caller!=0x4236FC)return false;
		auto* animation=CurrentAnimation;
		auto* parent=AnimExt::Fetch(animation)->ParentBuilding;
		if(!parent)parent=abstract_cast<BuildingClass*>(animation->OwnerObject);
		if(!Initialized)Sunlight::Configure();
		if(!Eligible(parent)||parent->IsFogged||animation->IsFogged||!Of(animation).Enabled)return false;
		auto* image=r->Stack<SHPStruct*>(4);const int number=r->Stack<int>(8);
		if(!image)return false;
		auto* material=Resolve(parent,image,Of(animation).File);if(!material)return false;
		auto it=std::find_if(material->Frames.begin(),material->Frames.end(),[&](const Frame& f){return f.Number==unsigned(number);});
		if(it==material->Frames.end()||!EnsureFrame(*material,*it)||!Match(*material,*it,image,number))return false;
		FramePin pin(*it);
		const int phase=Phase();BuildLighting(*material,*it,phase,image->GetData()->GetFrameHeader(number));
		std::array<DWORD,14> a;for(unsigned i=0;i<14;++i)a[i]=r->Stack<DWORD>(4+i*4);
		auto* surface=r->ECX<Surface*>();auto* palette=r->EDX<ConvertClass*>();
		InSunlightDraw=true;
		for(unsigned i=0;i<Bins;++i)if(!it->Lit[i].empty())
		{
			CC_Draw_Shape(surface,palette,reinterpret_cast<SHPStruct*>(it->Lit[i].data()),0,
				reinterpret_cast<Point2D*>(a[2]),reinterpret_cast<RectangleStruct*>(a[3]),BlitterFlags(a[4]),int(a[5]),int(a[6]),
				ZGradient(a[7]),int(std::clamp(std::lround(int(a[8])*(.4+i*.1)),0l,2000l)),int(a[9]),
				reinterpret_cast<SHPStruct*>(a[10]),int(a[11]),int(a[12]),int(a[13]));
		}
		InSunlightDraw=false;
		// Tiled effects retain their original shadow behavior. Ordinary building
		// animations join their owner's single ground shadow on the next redraw.
		if(caller==0x42382C && animation->Type->Shadow && States[parent].ShadowReady)
		{
			const auto anchor=*reinterpret_cast<Point2D*>(a[2]);
			const auto camera=TacticalClass::Instance->TacticalPos;
			auto& state=States[parent];
			auto& part=state.Components[animation];
			const bool changed=part.Seen<0 || part.Pixels!=&*it || part.WorldAnchor.X!=anchor.X+camera.X || part.WorldAnchor.Y!=anchor.Y+camera.Y;
			part={material,&*it,{anchor.X+camera.X,anchor.Y+camera.Y},parent->GetRenderCoords(),int(Unsorted::CurrentFrame)};
			AnimationOwners[animation]=parent;
			state.Maximum=std::max(state.Maximum,material->Maximum);
			if(changed){state.ShadowPhase=-1;state.Phase=-1;parent->MarkForRedraw();}
		}
		return true;
	}
	__declspec(naked) void ReturnBlit(){__asm {ret 38h}}
	// At423855 the caller already pushed seven DWORD arguments at423844,
	// 423849,42384C,42384D,42384E,42384F,423854. Discard these before the
	// native shared epilogue (which also runs the paired scope-end hook).
	__declspec(naked) void SkipShadowArguments()
	{
		__asm
		{
			add esp,1Ch
			push 4238A3h
			ret
		}
	}
	bool Render(TechnoClass* object,const Arguments& args)
	{
		if(!Initialized)Sunlight::Configure();
		if(InBodyNative||InSunlightDraw||!Eligible(object)||static_cast<BuildingClass*>(object)->IsFogged)return false;
		auto* image=reinterpret_cast<SHPStruct*>(args.A[0]);const int number=int(args.A[1]);
		if(!image)return false;
		auto* material=Resolve(object,image,Of(object).File);if(!material)return false;
		auto it=std::find_if(material->Frames.begin(),material->Frames.end(),[&](const Frame& f){return f.Number==unsigned(number);});
		if(it==material->Frames.end()||!EnsureFrame(*material,*it)||!Match(*material,*it,image,number))
		{if(auto state=States.find(object);state!=States.end())state->second.ShadowReady=false;Log("blocked","source-frame-mismatch",object,number);return false;}
		FramePin pin(*it);
		BodyContext body{object,image,material,&*it,number};
		struct Scope
		{
			BodyContext* Previous=CurrentBody;bool Native=InBodyNative;
			~Scope(){CurrentBody=Previous;InBodyNative=Native;}
		} scope;
		CurrentBody=&body;InBodyNative=true;States[object].ShadowReady=false;
		// Execute foundation/position/tint/depth preparation exactly once. The
		// existing final blit callback replaces only the matched source pixels.
		{Timing timing(4);args.Call(object,image,number);}
		return true;
	}
	__declspec(naked) void ReturnShape() { __asm { ret 40h } }
}

void Sunlight::Configure()
{
	Initialized=true;auto* ini=CCINIClass::INI_Rules;
	const auto timingModule=GetModuleHandleW(L"Kaleidoscope.dll");
	BeginScope=timingModule?reinterpret_cast<BeginTiming>(GetProcAddress(timingModule,"Kaleidoscope_BeginSunlightScope")):nullptr;
	EndScope=timingModule?reinterpret_cast<EndTiming>(GetProcAddress(timingModule,"Kaleidoscope_EndSunlightScope")):nullptr;
	Enabled=!ini || ini->ReadBool("AudioVisual","Sunlight.Enabled",true);
	UseTestDirectory=!ini || ini->ReadBool("AudioVisual","Sunlight.TestDirectory",true);
	Cycle=ini?std::clamp(ini->ReadInteger("AudioVisual","Sunlight.Cycle",3600),72,10000000):3600;
	Steps=ini?std::clamp(ini->ReadInteger("AudioVisual","Sunlight.Steps",72),8,360):72;
	Elevation=ini?std::clamp(ini->ReadDouble("AudioVisual","Sunlight.Elevation",45.),15.,85.):45.;
	Debug::Log("Sunlight: revision=6 state=%s cycle=%d steps=%d elevation=%.2f test-directory=%u resource-api=CCFile frame-cache-MiB=128 compact-frames=1 pid=%lu tick=%lu\n",Enabled?"ready":"disabled",Cycle,Steps,Elevation,unsigned(UseTestDirectory),GetCurrentProcessId(),GetTickCount());
}
void Sunlight::Clear(){Settings.clear();AnimationSettings.clear();AnimationOwners.clear();AnimationScopes.clear();CurrentAnimation=nullptr;ResidentFrames.clear();ResidentBytes=0;FrameAccess=0;LitFrames.clear();LitBytes=0;LitAccess=0;Materials.clear();States.clear();Initialized=Enabled=InSunlightDraw=InBodyNative=false;CurrentBody=nullptr;LightingObject=nullptr;Gain=1;Reports=MissingReports=ResourceReports=ShadowSkipReports=0;}
void Sunlight::InvalidateImage(SHPStruct* image)
{
	for(auto& [name,m]:Materials)if(m)std::erase_if(m->Matches,[&](const auto& p){return p.first.first==image;});
	// Recorded components are draw-time observations; discard them before a
	// demand-loaded image can be replaced, rather than retaining stale matches.
	for(auto& [object,state]:States){state.Components.clear();state.ShadowPhase=-1;state.BasePhase=-1;}
	AnimationOwners.clear();
	for(auto& [type,setting]:Settings)setting.BodyProbed=false;
}
void Sunlight::Remove(TechnoClass* object)
{
	if(auto i=States.find(object);i!=States.end())
	{
		for(auto& [animation,part]:i->second.Components)AnimationOwners.erase(animation);
		Dirty(i->second.WorldBounds);States.erase(i);
	}
}
void Sunlight::Update(TechnoExt* extension)
{
	if(!Initialized)Configure();auto* object=extension->OwnerObject();if(!Eligible(object))return;
	auto& setting=Of(object);
	if(!setting.BodyProbed)
	{
		auto* source=object->GetImage();
		setting.HasBody=source && Resolve(object,source,setting.File);
		setting.BodyProbed=true;
	}
	if(!setting.HasBody || static_cast<BuildingClass*>(object)->IsFogged)return;
	const int phase=Phase();auto& state=States[object];
	for(auto it=state.Components.begin();it!=state.Components.end();)
	{
		if(it->second.Seen<int(Unsorted::CurrentFrame)-1)
		{AnimationOwners.erase(it->first);it=state.Components.erase(it);state.ShadowPhase=state.Phase=-1;}
		else ++it;
	}
	if(state.Phase==phase)return;
	Dirty(state.WorldBounds);state.Phase=phase;
	const auto p=TacticalClass::CoordsToScreen(object->GetRenderCoords());
	// A bounded conservative envelope covers old/new cast directions and forces
	// static terrain to repaint before native object drawing, without color IO.
	const auto* image=object->GetImage();
	const int w=image?image->Width:256,h=image?image->Height:256;
	const int pad=int(state.Maximum*(.15+.17/std::tan(Elevation*.0174532925199433)))+256;
	state.WorldBounds={p.X-w/2-pad,p.Y-h/2-pad,w+pad*2,h+pad*2};Dirty(state.WorldBounds);object->MarkForRedraw();
}
int Sunlight::Intensity(TechnoClass* object,int value)
{
	return LightingObject==object?int(std::clamp(std::lround(value*Gain),0l,2000l)):value;
}

DEFINE_HOOK(0x705E00, TechnoClass_DrawShape_DynamicSunlight, 0x7)
{
	Arguments args;for(unsigned i=0;i<16;++i)args.A[i]=R->Stack<DWORD>(4+i*4);
	return Render(R->ECX<TechnoClass*>(),args)?reinterpret_cast<DWORD>(&ReturnShape):0;
}

void Sunlight::RemoveAnimation(AnimClass* animation)
{
	if(auto it=AnimationOwners.find(animation);it!=AnimationOwners.end())
	{
		if(auto state=States.find(it->second);state!=States.end())
		{state->second.Components.erase(animation);state->second.ShadowPhase=-1;state->second.Phase=-1;Dirty(state->second.WorldBounds);}
		AnimationOwners.erase(it);
	}
}
DWORD Sunlight::DrawAnimation(REGISTERS* r){return (RenderBodyBlit(r)||RenderAnimation(r))?reinterpret_cast<DWORD>(&ReturnBlit):0;}
DWORD Sunlight::SkipNativeAnimationShadow(AnimClass* animation)
{
	if(ShadowSkipReports++<8)Debug::Log("Sunlight: revision=6 state=prepared path=native-animation-shadow-skip discard-stack-bytes=28 animation=%u pid=%lu tick=%lu\n",animation->UniqueID,GetCurrentProcessId(),GetTickCount());
	return reinterpret_cast<DWORD>(&SkipShadowArguments);
}
bool Sunlight::HasAnimatedShadow(AnimClass* animation)
{
	const auto it=AnimationOwners.find(animation);
	if(it==AnimationOwners.end()||!Game::bDrawShadow)return false;
	const auto state=States.find(it->second);
	if(state==States.end() || !state->second.ShadowReady)return false;
	const auto part=state->second.Components.find(animation);
	return part!=state->second.Components.end() && !part->second.Pixels->Failed && part->second.Seen>=int(Unsorted::CurrentFrame)-1;
}
// Native DrawIt prologue: MOV AL,[8A0DF0] (5). All three native epilogues
// POP EDI/ESI/EBP/EBX; ADD ESP,100h; RET 8 are paired, including Phobos skips.
DEFINE_HOOK(0x422CA0, AnimClass_DrawIt_SunlightScope, 0x5)
{
	AnimationScopes.push_back(CurrentAnimation);CurrentAnimation=R->ECX<AnimClass*>();return 0;
}
DEFINE_HOOK_AGAIN(0x422FBF, AnimClass_DrawIt_SunlightScopeEnd, 0xA)
DEFINE_HOOK_AGAIN(0x42371B, AnimClass_DrawIt_SunlightScopeEnd, 0xA)
DEFINE_HOOK(0x4238A3, AnimClass_DrawIt_SunlightScopeEnd, 0xA)
{
	if(!AnimationScopes.empty()){CurrentAnimation=AnimationScopes.back();AnimationScopes.pop_back();}return 0;
}
