// SPDX-License-Identifier: GPL-3.0-or-later
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "extension.h"
#include "companion_ui.h"
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>

namespace {
void Check(bool ok,const char* what) {
    if (!ok) { std::fprintf(stderr,"FAIL %s\n",what); std::exit(1); }
}
struct Module {
    HMODULE image{};
    const YR_ExtensionApiV1* api{};
    const YR_ServiceHooksV1* hooks{};
    void* state{};
    YR_ExtensionHostV1 host{sizeof(host),2};
    void Load(const wchar_t* path) {
        image=LoadLibraryW(path);
        Check(image!=nullptr,"load");
        auto query=reinterpret_cast<YR_ExtensionQuery>(GetProcAddress(image,YR_EXTENSION_QUERY_EXPORT));
        auto services=reinterpret_cast<YR_ExtensionServicesQuery>(GetProcAddress(image,YR_SERVICES_QUERY_EXPORT));
        Check(query && services,"exports");
        api=query(2);
        hooks=services(1);
        Check(api && api->struct_size>=sizeof(*api) && api->abi_version==2 && api->start && api->stop &&
            hooks && hooks->abi_version==1 && hooks->struct_size>=sizeof(*hooks) &&
            hooks->publish && hooks->connect && hooks->disconnect,"ABI");
        Check(!api->start(&host,&state),"start");
    }
};
struct Slot { const void* data; uint32_t bytes; };
struct Registry {
    std::map<std::pair<std::string,uint32_t>,Slot> slots;
    bool publishing=true;
    int mode=0;
    static int32_t __cdecl Add(void* ctx,const char* id,uint32_t version,const void* data,uint32_t bytes) {
        auto& r=*static_cast<Registry*>(ctx);
        Check(r.publishing && id && *id && version && data && bytes,"publish");
        Check(r.slots.emplace(std::make_pair(id,version),Slot{data,bytes}).second,id);
        return 0;
    }
    static const void* __cdecl Find(void* ctx,const char* id,uint32_t version,uint32_t bytes) {
        auto& r=*static_cast<Registry*>(ctx);
        Check(!r.publishing && id,"two-phase registry");
        const bool peer=!std::strcmp(id,"Kaleidoscope.HUD");
        if (peer && r.mode==2) ++version; // registry only has an incompatible provider
        auto it=r.slots.find({id,version});
        if (it==r.slots.end() || bytes>it->second.bytes) return nullptr;
        if (peer && ((r.mode==1 && bytes>=sizeof(KaleidoscopeHudV1)) || r.mode==3)) return nullptr;
        return it->second.data;
    }
};
void Run(const wchar_t* first,const wchar_t* second) {
    Registry r;
    YR_ServicesV1 svc{sizeof(svc),1,&r,Registry::Add,Registry::Find};
    Module m[2];
    const int count=second ? 2 : 1;
    m[0].Load(first);
    if (second) m[1].Load(second);
    for (int i=0;i<count;++i) Check(!m[i].hooks->publish(m[i].state,&svc),"publish result");
    r.publishing=false;
    if (!second)
        for (const auto& [key,slot] : r.slots)
            std::printf("SERVICE\t%s\t%u\t%u\n",key.first.c_str(),key.second,slot.bytes);
    const auto* hud=static_cast<const PhobosHudV1*>(Registry::Find(&r,"Phobos.HUD",1,sizeof(PhobosHudV1)));
    Check(hud && !Registry::Find(&r,"Phobos.HUD",2,1),"own service");
    const auto* peer=Registry::Find(&r,"Kaleidoscope.HUD",1,sizeof(KaleidoscopeHudV1));
    Check((peer!=nullptr)==(second!=nullptr),"expected peer");
    if (second) std::printf("yr.unit.policy available %d\n",int(Registry::Find(&r,"yr.unit.policy",1,1)!=nullptr));
    for (int mode : {0,1,2,3,0}) {
        r.mode=mode;
        for (int i=0;i<count;++i) Check(!m[i].hooks->connect(m[i].state,&svc),"connect");
        Check(hud->companion==(mode ? nullptr : peer),"companion availability");
        for (int i=count-1;i>=0;--i) m[i].hooks->disconnect(m[i].state);
        Check(!hud->companion,"disconnect clears peer");
    }
    r.slots.clear();
    for (int i=count-1;i>=0;--i) {
        m[i].api->stop(m[i].state);
        Check(FreeLibrary(m[i].image)!=0,"release");
    }
}
}
int wmain(int argc,wchar_t** argv) {
    Check(argc==2 || argc==3,"Phobos [optional peer]");
    Run(argv[1],nullptr);
    if (argc==3) {
        Run(argv[1],argv[2]);
        Run(argv[2],argv[1]);
    }
    Run(argv[1],nullptr);
    std::puts("PASS service lifetime");
}
