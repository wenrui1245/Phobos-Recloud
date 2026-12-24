// SPDX-License-Identifier: GPL-3.0-or-later
{
    Verify(sightRadius && sightShare,"sight subscriptions");
    YR_BEventV1 sight{sizeof(sight)};
    sight.stage=YR_B_REVEAL_RADIUS;sight.actor={19,555,81,YR_TECHNO_BUILDING};
    sight.instance=81;sight.type_index=71;sight.owner={1,21,19};
    YR_BReplyV1 result{sizeof(result)};
    auto radius=[&](const char* id) {
        module.configure(module.user,&cfg,YR_TECHNO_BUILDING,71,id);
        return sightRadius(module.user,&sight,&result)==YR_B_SET ? result.value : -1;
    };
    Verify(radius("Wide")==-1 && radius("Blind")==0 && radius("Tower")==512,"reveal radius and bounds");
    sight.actor.kind=YR_TECHNO_UNIT;
    Verify(sightRadius(module.user,&sight,&result)==YR_B_PASS,"no building rule on same unit index");
    sight.stage=YR_B_SIGHT_SHARE;
    auto& a=sight.data.audience;
    a.subject=sight.owner;a.country="house";
    auto share=[&](int kind,int relation) {
        sight.kind=kind;a.relation=relation;a.viewer=relation==1 ? sight.owner : YR_BHouseV1{2,22,19};
        return sightShare(module.user,&sight,&result)==YR_B_SET ? result.value : -1;
    };
    Verify(share(1,1)==0 && share(2,3)==1 && share(3,3)==1,"country override same add/remove rule");
    a.country="BadCountry";
    Verify(share(1,2)==1 && share(2,3)==0 && share(3,1)==1,"global sight fallback");
    sight.actor.kind=YR_TECHNO_BUILDING;
    Verify(share(1,1)==1 && share(2,2)==0 && share(3,2)==0,"type over country and global");
    module.configure(module.user,&cfg,YR_TECHNO_BUILDING,71,"Blind");
    Verify(share(1,1)==0 && share(2,3)==0,"explicit none");
    module.configure(module.user,&cfg,YR_TECHNO_BUILDING,71,"Wide");
    Verify(!sightReads && share(1,3)==-1 && share(1,1)==0 && sightReads==1,
        "only unresolved Neutral calls read_house, never self");
    viewerMode=1;
    Verify(share(1,3)==1 && share(2,2)==1 && share(3,2)==1 && sightReads==4,
        "passive viewer in look, add and remove");
    viewerMode=0;
    Verify(share(1,2)==0 && share(2,3)==0 && share(3,3)==0,
        "Neutral country name alone is not passive");
    viewerMode=2;Verify(share(2,3)==-1,"viewer id changed");
    viewerMode=3;Verify(share(3,2)==-1,"viewer slot changed");
    viewerMode=-1;
    const int before=sightReads;
    a.viewer={1,22,19};
    Verify(sightShare(module.user,&sight,&result)==YR_B_PASS,"slot reused by stranger");
    a.viewer={2,21,19};
    Verify(sightShare(module.user,&sight,&result)==YR_B_PASS && sightReads==before,
        "owner id with wrong viewer slot");
    a.viewer={2,22,19};
    module.configure(module.user,&cfg,YR_TECHNO_BUILDING,71,"Wrong");
    Verify(share(1,1)==1 && share(4,1)==-1 && share(1,0)==-1,"rebind and invalid phase");
    ++a.subject.generation;
    Verify(share(2,2)==-1 && !word(module.user),"stale audience, no simulation changes");
    sight.stage=YR_B_REVEAL_RADIUS;
    Verify(radius("Wrong")==-1,"forget old radius");
    Verify(radius("Tower")==512,"rebind radius");
    sight.actor.registration=0;
    Verify(sightRadius(module.user,&sight,&result)==YR_B_PASS,"removed building");
    sight.actor.registration=556;sight.owner.generation=18;
    Verify(sightRadius(module.user,&sight,&result)==YR_B_PASS,"captured building with stale owner");
    sight.owner.generation=19;
    Verify(radius("Wrong")==-1,"reconfigured radius does not survive");
}
