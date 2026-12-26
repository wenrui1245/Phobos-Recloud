// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_api.h"
#include "techno_ref_api.h"
#include <array>
#include <cstdio>
#include <cstddef>
namespace PhobosDisplay {
// Offline viewer: copied public-reader values only, never native object layouts or pointers.
struct Inspector {
    YR_TechnoRefV1 chosen{};
    static unsigned char Column(char ch,int x) noexcept {
        static constexpr unsigned char digits[10][5]={
            {0x3e,0x51,0x49,0x45,0x3e},{0,0x42,0x7f,0x40,0},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4b,0x31},{0x18,0x14,0x12,0x7f,0x10},
            {0x27,0x45,0x45,0x45,0x39},{0x3c,0x4a,0x49,0x49,0x30},{1,0x71,9,5,3},{0x36,0x49,0x49,0x49,0x36},{6,0x49,0x49,0x29,0x1e}};
        static constexpr unsigned char letters[26][5]={
            {0x7e,9,9,9,0x7e},{0x7f,0x49,0x49,0x49,0x36},{0x3e,0x41,0x41,0x41,0x22},{0x7f,0x41,0x41,0x22,0x1c},{0x7f,0x49,0x49,0x49,0x41},
            {0x7f,9,9,9,1},{0x3e,0x41,0x49,0x49,0x7a},{0x7f,8,8,8,0x7f},{0,0x41,0x7f,0x41,0},{0x20,0x40,0x41,0x3f,1},
            {0x7f,8,0x14,0x22,0x41},{0x7f,0x40,0x40,0x40,0x40},{0x7f,2,0xc,2,0x7f},{0x7f,4,8,0x10,0x7f},{0x3e,0x41,0x41,0x41,0x3e},
            {0x7f,9,9,9,6},{0x3e,0x41,0x51,0x21,0x5e},{0x7f,9,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},{1,1,0x7f,1,1},
            {0x3f,0x40,0x40,0x40,0x3f},{0x1f,0x20,0x40,0x20,0x1f},{0x3f,0x40,0x38,0x40,0x3f},{0x63,0x14,8,0x14,0x63},{7,8,0x70,8,7},{0x61,0x51,0x49,0x45,0x43}};
        if(ch>='0'&&ch<='9')return digits[ch-'0'][x];
        if(ch>='a'&&ch<='z')ch-=32;
        if(ch>='A'&&ch<='Z')return letters[ch-'A'][x];
        if(ch=='-')return 8;if(ch==':')return x==2?0x14:0;
        if(ch=='/')return static_cast<unsigned char>(0x40>>x);
        if(ch=='.')return x==2?0x40:0;return 0;
    }
    void draw(const YR_BEventV1& e,const YR_TechnoReaderV1* reader) noexcept {
        constexpr auto bytes=offsetof(YR_TechnoReaderV1,read_condition)+sizeof(reader->read_condition);
        if(!reader||reader->struct_size<bytes||!reader->read_status||!reader->read_pose||!reader->read_actor_type||!reader->read_condition)return;
        const auto& marker=e.data.marker;
        if(!marker.render||!marker.render->blend||!(marker.flags&(YR_B_MARKER_SELECTED|YR_B_MARKER_HOVER)))return;
        if(chosen.registration && (chosen.registration!=e.actor.registration||chosen.generation!=e.actor.generation)) {
            YR_ActorConditionV1 active{};
            if(reader->read_condition(&chosen,YR_TECHNO_ANY_TYPE,&active)==YR_TECHNO_OK&&(active.flags&YR_CONDITION_SELECTED))return;
        }
        chosen=e.actor;
        YR_TechnoSnapshotV1 live{};YR_ActorStatusV1 status{};YR_ObjectPoseV1 pose{};YR_ActorTypeV1 type{};YR_ActorConditionV1 condition{};
        if(reader->read(&e.actor,YR_TECHNO_ANY_TYPE,&live)!=YR_TECHNO_OK)return;
        const bool hasStatus=reader->read_status(&e.actor,live.type_index,0,&status)==YR_TECHNO_OK;
        const bool hasPose=reader->read_pose(&e.actor,live.type_index,&pose)==YR_TECHNO_OK;
        const bool hasType=reader->read_actor_type(&e.actor,live.type_index,&type)==YR_TECHNO_OK;
        const bool hasCondition=reader->read_condition(&e.actor,live.type_index,&condition)==YR_TECHNO_OK;
        constexpr int W=252,H=134;
        std::array<uint32_t,W*H> pixels;pixels.fill(0xa0000000u);
        const auto text=[&](int row,const char* value){int x=5;const int y=4+row*10;
            for(int n=0;value[n]&&n<40;++n,x+=6)for(int col=0;col<5;++col){const auto bits=Column(value[n],col);
                for(int bit=0;bit<7;++bit)if(bits&(1u<<bit))pixels[size_t(y+bit)*W+x+col]=0xffffdd80u;}};
        char line[96]{};
        snprintf(line,sizeof line,"FRAME %llu  ID %d KIND %d",static_cast<unsigned long long>(e.tick),e.actor.id,e.actor.kind);text(0,line);
        snprintf(line,sizeof line,"TYPE %s / %d",hasType?type.id:"UNAVAILABLE",live.type_index);text(1,line);
        snprintf(line,sizeof line,"OWNER %d  HP %d / %d",live.owner_id,live.strength,marker.maximum);text(2,line);
        if(hasStatus){snprintf(line,sizeof line,"AMMO %d / %d  MISSION %d",status.ammo,status.capacity,status.mission);text(3,line);
            snprintf(line,sizeof line,"QUEUED %d  TARGET %d KIND %d",status.queued_mission,status.target.id,status.target.kind);text(4,line);
            snprintf(line,sizeof line,"WEAPON %d RANGE %d MIN %d",status.weapon_id,status.range,status.minimum_range);text(5,line);}
        if(hasPose){snprintf(line,sizeof line,"XYZ %d %d %d",pose.center_x,pose.center_y,pose.center_z);text(6,line);
            snprintf(line,sizeof line,"CELL %d %d  LEVEL %d",pose.cell_x,pose.cell_y,pose.height);text(7,line);
            snprintf(line,sizeof line,"AIR %d BRIDGE %d MIND %d",!!(pose.flags&YR_POSE_AIRBORNE),!!(pose.flags&YR_POSE_ON_BRIDGE),!!(pose.flags&YR_POSE_MIND_CONTROLLED));text(8,line);}
        if(hasCondition){snprintf(line,sizeof line,"RANK %d PASSENGERS %d",condition.rank,condition.passengers);text(9,line);
            snprintf(line,sizeof line,"EMP %d CLOAK %d DISABLED %d",!!(condition.flags&YR_CONDITION_EMP),!!(condition.flags&YR_CONDITION_CLOAKED),!!(condition.flags&YR_CONDITION_DEACTIVATED));text(10,line);
            snprintf(line,sizeof line,"IMMOBILE %d INVULNERABLE %d",!!(condition.flags&YR_CONDITION_IMMOBILIZED),!!(condition.flags&YR_CONDITION_INVULNERABLE));text(11,line);}
        if(hasType){snprintf(line,sizeof line,"ARMOR %d SPEED %d SIGHT %d",type.armor,type.speed,type.sight);text(12,line);}
        const YR_BRasterV1 raster{sizeof(YR_BRasterV1),4,4,W,H,uint32_t(pixels.size()),pixels.data()};marker.render->blend(&raster);
    }
};
}
