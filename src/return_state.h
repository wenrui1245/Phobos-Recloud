// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a_refs_api.h"
#include <map>
#include <bit>
#include <cmath>
#include <cstring>

namespace PhobosSimulation {
struct ReturnState {
    struct Live {YR_ObjectRefV1 ref;double factor;};
    struct Saved {YR_SavedObjectV1 key;uint32_t reserved;double factor;};
    static_assert(sizeof(Saved)==24);
    static constexpr uint32_t capacity=4096,bytes=8+capacity*sizeof(Saved);
    std::map<int,Live> shots;
    uint64_t digest{};
    static uint64_t word(const Live& r) {
        auto x=std::bit_cast<uint64_t>(r.factor)^uint64_t(r.ref.id)*0x9e3779b97f4a7c15ull;
        x=(x^(x>>30))*0xbf58476d1ce4e5b9ull;
        return x^(x>>27);
    }
    void clear() {shots.clear();digest=0;}
    void retire(int id) {
        auto it=shots.find(id);
        if (it!=shots.end()) {digest^=word(it->second);shots.erase(it);}
    }
    bool put(YR_ObjectRefV1 ref,double value) {
        if (!ref.generation || !ref.registration || ref.kind!=YR_REF_BULLET || ref.id<=0 ||
            !std::isfinite(value) || value<0. || shots.size()>=capacity) return false;
        auto [it,added]=shots.emplace(ref.id,Live{ref,value});
        if (added) digest^=word(it->second);
        return added;
    }
    bool save(uint8_t* data,const YR_ReferencesV1* refs) const {
        std::memset(data,0,bytes);
        uint32_t version=1,n=uint32_t(shots.size());
        std::memcpy(data,&version,4);std::memcpy(data+4,&n,4);data+=8;
        // One ordered pass over opted-in, still flying shots at save.
        // Bind by the host's saved vector ordinal and identity, never by ID alone.
        for (const auto& [id,v]:shots) {
            Saved row{{},0,v.factor};
            if (!refs || refs->persist(&v.ref,&row.key)!=1 ||
                row.key.kind!=YR_REF_BULLET || row.key.identity!=id) return false;
            std::memcpy(data,&row,sizeof(row));data+=sizeof(row);
        }
        return true;
    }
    static bool read(const uint8_t* data,ReturnState* runtime=nullptr,const YR_ReferencesV1* refs=nullptr) noexcept try {
        const auto* end=data+bytes;
        uint32_t version,n;
        std::memcpy(&version,data,4);std::memcpy(&n,data+4,4);data+=8;
        if (version!=1 || n>capacity || (n && runtime && !refs)) return false;
        int last=0;
        for (uint32_t i=0;i<n;++i) {
            Saved row{};
            std::memcpy(&row,data,sizeof(row));data+=sizeof(row);
            if (row.reserved || row.key.kind!=YR_REF_BULLET || row.key.identity<=last ||
                !std::isfinite(row.factor) || row.factor<0.) return false;
            last=row.key.identity;
            if (runtime) {
                YR_ObjectRefV1 ref{};
                if (refs->bind(&row.key,&ref)!=1 || ref.kind!=YR_REF_BULLET || ref.id!=last ||
                    !ref.generation || !ref.registration || !runtime->put(ref,row.factor)) return false;
            }
        }
        while (data<end) if (*data++) return false;
        return true;
    } catch (...) {return false;}
};
}
