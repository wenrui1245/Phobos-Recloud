// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>
#include <cassert>
// Independent schema-25 wire witness. Deliberately does not include src
// serializer headers: changing production layout must update this contract
// consciously, rather than make a test pass through the same sizeof expression.
namespace Save24 {
inline constexpr uint32_t Schema=25,PreviousSchema20Bytes=1898424;
// Deliberately retain explicit historical-length rejection probes.
inline constexpr uint32_t LegacyMissile32End=933928,LegacyPreWeaponBytes=1062624;
struct Section {uint32_t begin,bytes;constexpr uint32_t end() const {return begin+bytes;}};
inline constexpr Section Cargo{0,65544},Runs{65544,81928},Scale{147472,294920},Taunt{442392,262144},
    Return{704536,98312},Missile{802848,294920},Control{1097768,57352},Cadence{1155120,392},
    Grind{1155512,16400},Jam{1171912,5384},Weapon{1177296,213000},Radiation{1390296,16400},
    Meal{1406696,65544},Repair{1472240,136},Motion{1472376,196616},Delay{1668992,213000},
    PostHit{1881992,131104},Descent{2013096,32776},Interval{2045872,16392},FreeTrail{2062264,28680};
inline constexpr uint32_t Bytes=2090944,HeaderBytes=8,MissileVersion=13,MotionVersion=2;
static_assert(Cargo.end()==Runs.begin && Runs.end()==Scale.begin && Scale.end()==Taunt.begin &&
    Taunt.end()==Return.begin && Return.end()==Missile.begin && Missile.end()==Control.begin &&
    Control.end()==Cadence.begin && Cadence.end()==Grind.begin && Grind.end()==Jam.begin &&
    Jam.end()==Weapon.begin && Weapon.end()==Radiation.begin && Radiation.end()==Meal.begin &&
    Meal.end()==Repair.begin && Repair.end()==Motion.begin && Motion.end()==Delay.begin &&
    Delay.end()==PostHit.begin && PostHit.end()==Descent.begin && Descent.end()==Interval.begin && Interval.end()==FreeTrail.begin &&
    FreeTrail.end()==Bytes && FreeTrail.bytes==HeaderBytes+1024*28);
struct Actor {int32_t id,kind;};
struct Object {uint32_t kind;int32_t ordinal,identity;};
struct House {int32_t slot,id;};
struct Point {int32_t x,y,z;};
struct MissileCursor {int32_t remaining;Point aim;int32_t firer,airborne;double preaim;int32_t groupType,groupOrder,chase,flags;};
struct MissileRow {Object key;MissileCursor cursor;uint32_t stamp;};
struct MotionRow {Actor actor;int32_t type,slot,owner,tick;uint32_t flags;Point last;uint64_t lease;};
struct DelayTimer {int32_t type,house,owner,weapon,slot,shot,start,duration,channel,target,target_kind,x,y,z;};
struct DelayRow {Actor actor;Object animation;DelayTimer timer;};
struct WeaponRow {Actor actor;int32_t type,slot,owner,weapon,shot,fired,start,duration,sequence,next,launch;};
struct RadiationRow {int32_t serial,type,x,y,radius,start,level,expires;House owner;Actor source;int32_t warhead,projectile,last,reserved;};
static_assert(sizeof(MissileRow)==72 && offsetof(MissileRow,cursor)==16 && offsetof(MissileCursor,flags)==44);
static_assert(sizeof(MotionRow)==48 && offsetof(MotionRow,lease)==40 && Motion.bytes==8+4096*48);
static_assert(sizeof(DelayRow)==76 && offsetof(DelayRow,timer)==20 && offsetof(DelayTimer,slot)==16);
static_assert(sizeof(WeaponRow)==52 && offsetof(WeaponRow,slot)==12 && sizeof(RadiationRow)==64);
inline constexpr uint32_t MissileFlags=Missile.begin+HeaderBytes+offsetof(MissileRow,cursor)+offsetof(MissileCursor,flags);
inline constexpr uint32_t DelaySlot=HeaderBytes+offsetof(DelayRow,timer)+offsetof(DelayTimer,slot);
inline constexpr uint32_t DelayAnimKind=HeaderBytes+offsetof(DelayRow,animation)+offsetof(Object,kind);
inline constexpr uint32_t DelayAnimOrdinal=HeaderBytes+offsetof(DelayRow,animation)+offsetof(Object,ordinal);
inline constexpr uint32_t WeaponSlot=HeaderBytes+offsetof(WeaponRow,slot);
template<class T> T Read(const std::vector<uint8_t>& bytes,uint32_t at) {
    assert(size_t(at)+sizeof(T)<=bytes.size());T out{};std::memcpy(&out,bytes.data()+at,sizeof(out));return out;
}
template<class T> void Write(std::vector<uint8_t>& bytes,uint32_t at,T value) {
    assert(size_t(at)+sizeof(T)<=bytes.size());std::memcpy(bytes.data()+at,&value,sizeof(value));
}
}
