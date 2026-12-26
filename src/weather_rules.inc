// SPDX-License-Identifier: GPL-3.0-or-later
// Bind once using the same keys, ranges and defaults as Phobos-Mix Misc/Weather.cpp.
namespace WeatherDetail {
static void Wth_Col(int* d,int r,int g,int b) {d[0]=r;d[1]=g;d[2]=b;}
static void Defaults(YR_WeatherDetailV1& out)
{
	auto& g_Cfg=out.cfg;auto& g_Kind=out.kind;
    YR_WeatherKindV1* k;

	out.draw_mode=0;out.cloud_styles=1;


	g_Cfg.speedScale = 100;
	g_Cfg.imageSpeed = 100;

	g_Cfg.smokeLifeLo = 30;  g_Cfg.smokeLifeHi = 44;
	g_Cfg.smokeALo = 90;     g_Cfg.smokeAHi = 140;
	g_Cfg.smokeR = 8;
	g_Cfg.smokeGrowLo = 3;   g_Cfg.smokeGrowHi = 6;
	g_Cfg.rippleLo = 5;      g_Cfg.rippleHi = 9;

	g_Cfg.cloudOpacity = 64;        /* 云心压暗 25%: 再重就像"天黑了"而不是"过云" */
	g_Cfg.cloudScale = 400;         /* 一团云约 400px, 一屏七八团 */
	g_Cfg.cloudSpeedX = 2;
	g_Cfg.cloudSpeedY = 1;
	g_Cfg.cloudStyle = 0;           /* cumulus */
	/* 雾气底浓度: 薄处也留 20%, 整屏都有雾 => 找不到"雾从哪儿开始" */
	g_Cfg.cloudFogFloor = 20;

	/* 雷电: 打闪 + 打雷。间隔按**逻辑帧**给 (游戏里时间与帧号绑定), 60 帧下
	 * 5~15 秒; 换成 30 帧玩就是 10~30 秒, 与游戏自己的时间一致。 */
	g_Cfg.thFlash = 110;
	g_Cfg.thBolt = 1;
	g_Cfg.thVol = 100;
	g_Cfg.thLo = 300;
	g_Cfg.thHi = 900;
	g_Cfg.rainVol = 100;
	g_Cfg.rainSnd = 1;
	g_Cfg.snowVol = 100;
	g_Cfg.snowSnd = 1;
	g_Cfg.powderLifeLo = 30;
	g_Cfg.powderLifeHi = 60;
	g_Cfg.lightMix = 70;
	Wth_Col(g_Cfg.thCol, 176, 194, 228);

	Wth_Col(g_Cfg.smokeLight, 178, 176, 172);
	Wth_Col(g_Cfg.smokeDark, 70, 66, 62);

	/* 雨: 细长线, 带风, 落地溅水花 */
	k = &g_Kind[0];
	k->density = 1100;
	k->vLo = 600;   k->vHi = 1020;
	k->aLo = 150;   k->aHi = 220;
	k->lenLo = 12;  k->lenHi = 24;
	k->sizeLo = 1;  k->sizeHi = 2;
	k->windLo = -22; k->windHi = -22;
	k->splashLo = 9; k->splashHi = 9;
	k->splashRate = 55;
	k->head = 0;
	k->lit = 1;
	k->fade = 0;
	Wth_Col(k->colA, 206, 227, 252);
	Wth_Col(k->colB, 206, 227, 252);

	/* 雪: 慢、造型随机的片、左右摇摆, 落地只有一点点雪粉 (不是水花) */
	k = &g_Kind[1];
	k->density = 1100;
	k->vLo = 22;    k->vHi = 67;
	k->aLo = 185;   k->aHi = 255;
	k->sizeLo = 1;  k->sizeHi = 1;
	k->spread = 45;
	k->sway = 1;
	k->bigRate = 25;
	k->windLo = 0;  k->windHi = 0;
	k->splashLo = 2; k->splashHi = 2;
	k->splashRate = 9;
	k->head = 1;
	k->lit = 1;
	Wth_Col(k->colA, 246, 250, 255);
	Wth_Col(k->colB, 246, 250, 255);

	/* 火雨: 快、亮、带烟 */
	k = &g_Kind[2];
	k->density = 7500;
	k->vLo = 840;   k->vHi = 1560;
	k->aLo = 190;   k->aHi = 240;
	k->lenLo = 20;  k->lenHi = 38;
	k->sizeLo = 2;  k->sizeHi = 2;
	k->spread = 15;
	k->splashLo = 8; k->splashHi = 8;
	k->splashRate = 12;
	k->head = 2;
	k->alwaysParticle = 1;
	k->fade = 25;                   /* 尾端留 1/4 alpha, 与烟柱起点接得上 */
	k->tailSmoke = 150;
	k->plume = 22;
	k->smokeLo = 20; k->smokeHi = 34;
	Wth_Col(k->colA, 255, 196, 84);   /* 拖尾根: 亮橙 */
	Wth_Col(k->colB, 150, 28, 10);    /* 尾端: 暗红 */
	Wth_Col(k->colC, 255, 252, 220);  /* 头部: 白热 */
}


#define WTH_KCFG(p,i) {p "Density",&g_Kind[i].density},{p "SplashRate",&g_Kind[i].splashRate}
#define WTH_KPAIR(p,i) {p "Size",&g_Kind[i].sizeLo,&g_Kind[i].sizeHi},{p "Speed",&g_Kind[i].vLo,&g_Kind[i].vHi},{p "Alpha",&g_Kind[i].aLo,&g_Kind[i].aHi},{p "Len",&g_Kind[i].lenLo,&g_Kind[i].lenHi},{p "Splash",&g_Kind[i].splashLo,&g_Kind[i].splashHi}
#define WTH_CLAMP(v,l,h) v=(v<l ? l:v>h ? h:v)
#define WTH_PAIRCLAMP(lo,hi,l,h) do {WTH_CLAMP(lo,l,h);WTH_CLAMP(hi,l,h);if (hi<lo) hi=lo;} while(0)
static void Bind(ReadRule& ini,YR_SceneRulesDataV1& scene) {
    auto& out=scene.weather;Defaults(out);
    auto& g_Cfg=out.cfg;auto& g_Kind=out.kind;int i;
	const struct { const char* k; int* p; } t[] = {
		{ "SpeedScale", &g_Cfg.speedScale },  { "ImageSpeed", &g_Cfg.imageSpeed },
		WTH_KCFG("Rain", 0),
		WTH_KCFG("Snow", 1),
		WTH_KCFG("Fire", 2),
		{ "SnowBigRate", &g_Kind[1].bigRate },
		{ "FireTailSmoke", &g_Kind[2].tailSmoke },
		{ "FirePlume",     &g_Kind[2].plume },
		{ "SmokeRadius",   &g_Cfg.smokeR },
		{ "CloudOpacity",  &g_Cfg.cloudOpacity }, { "CloudScale", &g_Cfg.cloudScale },
		{ "CloudFogFloor", &g_Cfg.cloudFogFloor },
		{ "ThunderFlash",  &g_Cfg.thFlash },      { "ThunderBolt", &g_Cfg.thBolt },
		{ "ThunderVolume", &g_Cfg.thVol },
		{ "RainVolume",    &g_Cfg.rainVol },      { "RainSoundEnable", &g_Cfg.rainSnd },
		{ "SnowVolume",    &g_Cfg.snowVol },      { "SnowSoundEnable", &g_Cfg.snowSnd },
		{ "WeatherLightMix", &g_Cfg.lightMix }
	};
	const struct { const char* k; int* lo; int* hi; } t2[] = {
		WTH_KPAIR("Rain", 0),
		WTH_KPAIR("Snow", 1),
		WTH_KPAIR("Fire", 2),
		{ "FireSmoke",  &g_Kind[2].smokeLo, &g_Kind[2].smokeHi },
		{ "SnowPowderLife", &g_Cfg.powderLifeLo, &g_Cfg.powderLifeHi },
		{ "RainWind",   &g_Kind[0].windLo, &g_Kind[0].windHi },
		{ "SnowWind",   &g_Kind[1].windLo, &g_Kind[1].windHi },
		{ "RippleSize", &g_Cfg.rippleLo,   &g_Cfg.rippleHi },
		{ "SmokeLife",  &g_Cfg.smokeLifeLo, &g_Cfg.smokeLifeHi },
		{ "SmokeAlpha", &g_Cfg.smokeALo,    &g_Cfg.smokeAHi },
		{ "SmokeGrow",  &g_Cfg.smokeGrowLo, &g_Cfg.smokeGrowHi },
		{ "ThunderFrames", &g_Cfg.thLo,     &g_Cfg.thHi }
	};
	const struct { const char* k; int* rgb; } c[] = {
		{ "RainColor",       g_Kind[0].colA },
		{ "SnowColor",       g_Kind[1].colA },
		{ "FireHeadColor",   g_Kind[2].colC },
		{ "FireMidColor",    g_Kind[2].colA },
		{ "FireEndColor",    g_Kind[2].colB },
		{ "SmokeLightColor", g_Cfg.smokeLight },
		{ "SmokeDarkColor",  g_Cfg.smokeDark },
		{ "ThunderColor",    g_Cfg.thCol }
	};

    for (const auto& row:t) {int32_t value{};if (ParseInt(ini.weather(row.k),value)) *row.p=value;}
    const auto pair=[&](const char* key,int& lo,int& hi) {
        const auto text=ini.weather(key);const auto comma=text.find(',');int32_t a{},b{};
        if (comma==text.npos) {if (ParseInt(text,a)) lo=hi=a;}
        else if (ParseInt(text.substr(0,comma),a) && ParseInt(text.substr(comma+1),b)) {lo=a;hi=b;}
    };
    for (const auto& row:t2) pair(row.k,*row.lo,*row.hi);
    pair("CloudSpeed",g_Cfg.cloudSpeedX,g_Cfg.cloudSpeedY);
    for (const auto& row:c) {
        auto text=ini.weather(row.k);int32_t rgb[3]{};
        if (ParseRGB(text,rgb)) {for (int j=0;j<3;++j) row.rgb[j]=rgb[j];continue;}
        text=trim(text);if (!text.empty() && text.front()=='#') text.remove_prefix(1);
        if (text.size()>2 && text[0]=='0' && (text[1]=='x' || text[1]=='X')) text.remove_prefix(2);
        if (text.size()!=3 && text.size()!=6) continue;
        uint32_t value=0;bool good=true;
        for (char ch:text) {const int n=ch>='0'&&ch<='9'?ch-'0':ch>='a'&&ch<='f'?ch-'a'+10:ch>='A'&&ch<='F'?ch-'A'+10:-1;if(n<0){good=false;break;}value=value*16+unsigned(n);}
        if (good) for(int j=0;j<3;++j) row.rgb[j]=text.size()==3 ? int((value>>((2-j)*4))&15)*17:int((value>>((2-j)*8))&255);
    }
    const char* styles[]={"cumulus","big","small","sheet","overcast","patchy","streak","cirrus"};
    auto text=ini.weather("CloudStyle");uint32_t mask=0;
    while (!text.empty()) {
        auto comma=text.find(',');auto token=trim(text.substr(0,comma));int32_t index=-1;
        if (!ParseInt(token,index)) for(int j=0;j<8;++j) if(token.size()==strlen(styles[j]) && !_strnicmp(token.data(),styles[j],token.size())) {index=j;break;}
        if (unsigned(index)<8) mask|=1u<<index;
        if(comma==text.npos) break;text.remove_prefix(comma+1);
    }
    if(mask) out.cloud_styles=mask;
    auto mode=trim(ini.weather("DrawMode"));int32_t modeNumber{};out.draw_mode=(mode.size()==8 && !_strnicmp(mode.data(),"particle",8)) || (ParseInt(mode,modeNumber)&&modeNumber==1);
    for(i=0;i<3;++i) {g_Kind[0].colB[i]=g_Kind[0].colA[i];g_Kind[1].colB[i]=g_Kind[1].colA[i];}
	WTH_CLAMP(g_Cfg.speedScale, 5, 1000);
	WTH_CLAMP(g_Cfg.imageSpeed, 5, 1000);
	WTH_CLAMP(g_Cfg.smokeR, 1, 8);
	WTH_CLAMP(g_Cfg.cloudOpacity, 0, 255);
	WTH_CLAMP(g_Cfg.cloudScale, 32, 4096);
	WTH_CLAMP(g_Cfg.cloudFogFloor, 0, 100);
	WTH_CLAMP(g_Cfg.thFlash, 0, 255);
	WTH_CLAMP(g_Cfg.thVol, 0, 200);
	WTH_PAIRCLAMP(g_Cfg.thLo, g_Cfg.thHi, 30, 3600);
	WTH_CLAMP(g_Cfg.rainVol, 0, 200);
	WTH_CLAMP(g_Cfg.lightMix, 0, 100);
	WTH_CLAMP(g_Cfg.snowVol, 0, 200);
	g_Cfg.thBolt = g_Cfg.thBolt ? 1 : 0;
	g_Cfg.rainSnd = g_Cfg.rainSnd ? 1 : 0;
	g_Cfg.snowSnd = g_Cfg.snowSnd ? 1 : 0;

	for (i = 0; i < 3; i++)
	{
		YR_WeatherKindV1* k = &g_Kind[i];

		if (k->density < 100) k->density = 100;     /* 除数: 太小会布出天量粒子 */
		WTH_PAIRCLAMP(k->vLo, k->vHi, 1, 8000);
		WTH_PAIRCLAMP(k->aLo, k->aHi, 1, 255);
		WTH_PAIRCLAMP(k->lenLo, k->lenHi, 0, 200);
		WTH_PAIRCLAMP(k->sizeLo, k->sizeHi, 1, 4);
		WTH_PAIRCLAMP(k->windLo, k->windHi, -300, 300);
		WTH_PAIRCLAMP(k->splashLo, k->splashHi, 0, 8);
		WTH_CLAMP(k->spread, 0, 200);
		WTH_CLAMP(k->sway, 0, 4);
		WTH_CLAMP(k->bigRate, 0, 100);
		WTH_CLAMP(k->splashRate, 0, 2000);
		WTH_CLAMP(k->fade, 0, 90);
		WTH_CLAMP(k->tailSmoke, 0, 255);
		WTH_CLAMP(k->plume, 0, 64);
		if (k->smokeHi > 0) WTH_PAIRCLAMP(k->smokeLo, k->smokeHi, 1, 250);
	}
	WTH_PAIRCLAMP(g_Cfg.smokeLifeLo, g_Cfg.smokeLifeHi, 2, 250);
	WTH_PAIRCLAMP(g_Cfg.smokeALo, g_Cfg.smokeAHi, 1, 255);
	WTH_PAIRCLAMP(g_Cfg.smokeGrowLo, g_Cfg.smokeGrowHi, 0, 64);
	WTH_PAIRCLAMP(g_Cfg.rippleLo, g_Cfg.rippleHi, 2, 12);
	WTH_PAIRCLAMP(g_Cfg.powderLifeLo, g_Cfg.powderLifeHi, 1, 200);
    // Common fields share the same rendering inputs; no parallel source of defaults.
    scene.cloud_opacity=g_Cfg.cloudOpacity;scene.thunder_flash=g_Cfg.thFlash;
    scene.thunder_bolt=g_Cfg.thBolt;scene.thunder_min=g_Cfg.thLo;scene.thunder_max=g_Cfg.thHi;
    scene.rain_volume=g_Cfg.rainVol;scene.snow_volume=g_Cfg.snowVol;scene.thunder_volume=g_Cfg.thVol;
    scene.rain_sound_enable=g_Cfg.rainSnd;scene.snow_sound_enable=g_Cfg.snowSnd;
    scene.rain_color=(g_Kind[0].colA[0]<<16)|(g_Kind[0].colA[1]<<8)|g_Kind[0].colA[2];
    scene.snow_color=(g_Kind[1].colA[0]<<16)|(g_Kind[1].colA[1]<<8)|g_Kind[1].colA[2];
    scene.thunder_color=(g_Cfg.thCol[0]<<16)|(g_Cfg.thCol[1]<<8)|g_Cfg.thCol[2];
    scene.present|=YR_SCENE_WEATHER_DETAIL;
}
#undef WTH_KCFG
#undef WTH_KPAIR
#undef WTH_CLAMP
#undef WTH_PAIRCLAMP
}
