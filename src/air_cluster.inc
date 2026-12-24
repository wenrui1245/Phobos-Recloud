// SPDX-License-Identifier: GPL-3.0-or-later
// SWType/AirCluster.cpp: candidates are occupied cells in (y,x) order.
// Use the live air tracker plus current descents. No references or cached scores across calls.
namespace AirCluster {
using Sample=decltype(YR_BOperationsV1::air_sample);
void bind(SuperPrograms& p,const Rules& c,int index) {
    char name[64]{};
    if (c.text("SW.AITargeting",name)==Result::Applied && !_stricmp(name,"AirCluster"))
        p.radii.emplace(index,c.real("SW.AITargeting.AirCluster.Radius",4.0,0.0,DBL_MAX));
}
struct Point { int y,x; };
struct Row { int y; size_t begin,end; };

// Only on an explicit AirCluster pick. The SDK offers neither a global
// airborne count nor a nonempty-region mask. Read each regional list once.
// Count repeated Xs via iterator distances, not pairwise unit comparisons.
int32_t __cdecl pick(void* user,const YR_BEventV1* e,YR_BReplyV1* out) noexcept {
    if (!user || !e || e->struct_size<sizeof(*e) || !out || out->struct_size<sizeof(*out) ||
        e->stage!=YR_B_SW_PICK || !e->owner.generation || e->owner.id<0) return YR_B_PASS;
    const auto& p=static_cast<State*>(user)->supers;
    const auto configIt=p.radii.find(e->type_index);
    if (!p.pick || !p.sample || configIt==p.radii.end()) return YR_B_PASS;
    const auto& drops=static_cast<State*>(user)->descent;
    const bool supplement=drops.first && drops.bound && drops.enabled && drops.edge && drops.query;
    const auto same=[](const YR_TechnoRefV1& a,const YR_TechnoRefV1& b) noexcept {
        return a.id==b.id && a.kind==b.kind && a.generation==b.generation &&
            a.registration==b.registration;
    };
    auto eligible=e->kind==YR_B_PICK_ELIGIBLE ? e->data.pick.eligible:nullptr;
    const auto reject=[&]() noexcept { out->value=-1;return YR_B_SET; };
    try {
        std::vector<Point> points;
        std::vector<int> overlap;
        for (int region=0;region<400;++region) {
            const int n=p.sample(e->owner,region,-1,nullptr);
            if (n<0) return reject();
            for (int ordinal=0;ordinal<n;++ordinal) {
                YR_BAirSampleV1 s{sizeof(s)};
                const int rc=p.sample(e->owner,region,ordinal,&s);
                if (!rc) continue;
                if (rc!=1 || s.struct_size<sizeof(s)) return reject();
                if (supplement) {
                    const auto it=drops.active.find(s.actor.id);
                    if (it!=drops.active.end() && same(it->second.ref,s.actor))
                        overlap.push_back(s.actor.id);
                }
                if (!s.allied && !s.cloaked) points.push_back({s.y,s.x});
            }
        }
        if (supplement) {
            // D263 keeps just the active descending actors. Query untracked
            // ones by full reference under this pick's borrowed read scope.
            std::sort(overlap.begin(),overlap.end());
            for (int id=drops.first;id;) {
                const auto it=drops.active.find(id);
                if (it==drops.active.end()) return reject();
                const auto& row=it->second;
                id=row.next;
                if (std::binary_search(overlap.begin(),overlap.end(),row.ref.id)) continue;
                YR_BAirSampleV1 s{sizeof(s)};
                s.actor=row.ref;
                const int rc=p.sample(e->owner,-1,0,&s);
                if (!rc) continue;
                if (rc!=1 || s.struct_size<sizeof(s) || !same(s.actor,row.ref)) return reject();
                if (!s.allied && !s.cloaked) points.push_back({s.y,s.x});
            }
        }
        if (points.empty()) return reject();
        std::sort(points.begin(),points.end(),[](Point a,Point b){
            return a.y!=b.y ? a.y<b.y : a.x<b.x;
        });
        std::vector<Row> rows;
        for (size_t i=0;i<points.size();) {
            const size_t begin=i++;
            while (i<points.size() && points[i].y==points[begin].y) ++i;
            rows.push_back({points[begin].y,begin,i});
        }
        const double radius=configIt->second;
        const double square=radius*radius;
        size_t best=0,first=0;
        Point winner{},unfiltered{};
        size_t highest=0;
        for (size_t i=0;i<points.size();++i) {
            const auto center=points[i];
            if (i && points[i-1].x==center.x && points[i-1].y==center.y) continue;
            while (rows[first].y<center.y-radius) ++first;
            size_t score=0;
            for (size_t j=first;j<rows.size() && rows[j].y<=center.y+radius;++j) {
                const auto& row=rows[j];
                const double dy=double(row.y)-center.y;
                if (dy*dy>square) continue;
                const double dx=std::sqrt(square-dy*dy);
                const auto end=points.begin()+row.end;
                const auto left=std::lower_bound(points.begin()+row.begin,end,center.x-dx,
                    [](Point pt,double x){return pt.x<x;});
                score+=std::upper_bound(left,end,center.x+dx,
                    [](double x,Point pt){return x<pt.x;})-left;
            }
            if (score<=best) continue;
            // Only a better distinct cell needs a host query. Preserve the
            // unfiltered leader for a late loss of the borrowed callback.
            if (eligible) {
                if (score>highest) {unfiltered=center;highest=score;}
                const int result=eligible(center.x,center.y);
                if (!result) continue;
                if (result!=1) {
                    eligible=nullptr;winner=unfiltered;best=highest;
                    if (best==points.size()) break;
                    continue;
                }
            }
            winner=center;best=score;
            if (best==points.size()) break;
        }
        if (!best) return reject();
        out->value=1;out->dx=winner.x;out->dy=winner.y;
    } catch (...) { return reject(); }
    return YR_B_SET;
}
}
