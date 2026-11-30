#pragma once
class REGISTERS;
class AnimClass;
class TechnoClass;
class TechnoExt;
struct SHPStruct;
namespace Sunlight
{
	void Clear();
	void RemoveAnimation(AnimClass*);
	unsigned long DrawAnimation(REGISTERS*);
	bool HasAnimatedShadow(AnimClass*);
	unsigned long SkipNativeAnimationShadow(AnimClass*);
	void Configure();
	void Update(TechnoExt*);
	void Remove(TechnoClass*);
	void InvalidateImage(SHPStruct*);
	int Intensity(TechnoClass*, int);
}
