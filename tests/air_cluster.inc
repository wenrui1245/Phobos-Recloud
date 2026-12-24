// SPDX-License-Identifier: GPL-3.0-or-later
{
    Verify(swPick!=nullptr,"air tracker callback");
    YR_BEventV1 request{sizeof(request)};
    request.stage=YR_B_SW_PICK;request.owner={1,22,6};
    YR_BReplyV1 reply{};
    const auto selectAir=[&](int index,int mode) {
        request.type_index=index;sampleMode=mode;sampleReads=0;
        reply={sizeof(reply)};
        return swPick(module.user,&request,&reply);
    };
    Verify(selectAir(2,0)==YR_B_PASS && !sampleReads,"no native mode scan");
    Verify(selectAir(0,0)==YR_B_SET && reply.value==1 && reply.dx==7 && reply.dy==5 &&
        sampleReads==408,"radius defaults to four, include boundary, filter cloaked and allied");
    Verify(selectAir(1,0)==YR_B_SET && reply.value==1 && reply.dx==11 && reply.dy==5,
        "radius zero still counts stacked occupants");
    Verify(selectAir(1,3)==YR_B_SET && reply.dx==6 && reply.dy==5,"fresh changed positions");
    Verify(selectAir(0,1)==YR_B_SET && reply.value==-1 &&
           selectAir(0,2)==YR_B_SET && reply.value==-1,"empty or late sample failure rejects partial pick");
    static int checks{},gate{};
    request.data.pick.eligible=[](int32_t x,int32_t y)->int32_t {
        ++checks;
        if (gate==1) return x!=7 || y!=5;
        if (gate==2) return 0;
        if (gate==3 && x==7) return -1;
        if (gate==4) return x!=11;
        if (gate==5) return x!=6;
        if (gate==6) return x==6 ? 0:-1;
        return 1;
    };
    Verify(selectAir(0,0)==YR_B_SET && reply.dx==7 && !checks,"old kind never uses new field");
    request.kind=YR_B_PICK_ELIGIBLE;
    gate=1;
    Verify(selectAir(0,0)==YR_B_SET && reply.value==1 && reply.dx==6 && reply.dy==5 &&
        checks==2 && sampleReads==408,"illegal highest score keeps legal first tie");
    checks=0;gate=2;
    Verify(selectAir(0,0)==YR_B_SET && reply.value==-1 && checks==4,
        "no legal center probes each distinct cell once");
    checks=0;gate=3;
    Verify(selectAir(0,0)==YR_B_SET && reply.value==1 && reply.dx==7 && reply.dy==5 && checks==2,
        "late eligibility error restores unfiltered winner");
    checks=0;gate=6;
    Verify(selectAir(1,0)==YR_B_SET && reply.dx==11 && reply.dy==5 && checks==2,
        "late error resumes unfiltered scoring without a second pass");
    checks=0;gate=4;
    Verify(selectAir(1,0)==YR_B_SET && reply.dx==6 && reply.dy==5 && checks==2,
        "zero radius refuses illegal stack without counting it twice");
    checks=0;gate=5;
    Verify(selectAir(0,0)==YR_B_SET && reply.dx==7 && reply.dy==5 && checks==2,
        "skip first illegal cell then accept full coverage");
    checks=0;
    Verify(selectAir(0,2)==YR_B_SET && reply.value==-1 && !checks,
        "failed sample never probes incomplete data");
    const auto airGate=request.data.pick.eligible;
    request.data.pick.eligible=nullptr;
    Verify(selectAir(0,0)==YR_B_SET && reply.dx==7 && reply.dy==5 && !checks,
        "missing eligibility retains host final validation");
    // A descent on the existing stack must not outweigh two contacts
    // sharing a different cell. Exercise both paths in the same request.
    YR_BEventV1 drop{sizeof(drop),YR_B_DESCENT};
    drop.owner=request.owner;drop.type_index=1;
    const auto edge=[&](int id,bool add,uint64_t reg) {
        drop.actor={6,reg,id,YR_TECHNO_INFANTRY};drop.kind=add;
        Verify(p05Edge && p05Edge(module.user,&drop,nullptr)==YR_B_PASS,"N054 descent edge");
    };
    edge(48,true,148);
    Verify(selectAir(1,4)==YR_B_SET && reply.dx==11 && sampleReads==408,
        "tracked descent is sampled just once");
    edge(49,true,149);edge(49,true,149);edge(49,false,999);
    const auto airWord=word(module.user);
    Verify(selectAir(1,4)==YR_B_SET && reply.dx==6 && reply.dy==5 && sampleReads==409 &&
        word(module.user)==airWord,"N054 untracked descent ties stack, no duplicate or state mutation");
    for(int mode=5;mode<=7;++mode)
        Verify(selectAir(1,mode)==YR_B_SET && reply.dx==11 && sampleReads==409,
            "landed, allied and cloaked descents skipped");
    for(int mode=8;mode<=10;++mode)
        Verify(selectAir(1,mode)==YR_B_SET && reply.value==-1 && sampleReads==409,
            "failed, stale and short samples never commit a partial pick");
    gate=5;request.data.pick.eligible=airGate;
    Verify(selectAir(1,4)==YR_B_SET && reply.dx==11 && sampleReads==409,
        "N054 supplemental center still subject to live target rules");
    request.data.pick.eligible=nullptr;
    edge(49,false,149);edge(48,false,148);
    Verify(selectAir(1,4)==YR_B_SET && reply.dx==11 && sampleReads==408,
        "descent removal restores the tracker-only query");
    sampleMode=0;
}
