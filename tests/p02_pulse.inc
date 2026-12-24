// SPDX-License-Identifier: GPL-3.0-or-later
{
    auto saved=pulse.data.pulse;
    struct Occupants {int at,limit,fail;};
    Occupants rows{0,33,-1};
    pulse.data.pulse.context=&rows;
    pulse.data.pulse.next=[](void* ptr,YR_BOccupantV1* out)->int32_t {
        auto& it=*static_cast<Occupants*>(ptr);
        if (it.at==it.fail) return -1;
        if (it.at==it.limit) return 0;
        *out={};++it.at;
        out->techno={19,uint64_t(400+it.at),it.at,YR_TECHNO_INFANTRY};
        return 1;
    };
    pulse.kind=YR_B_ANIM_DIRECT;
    Verify(boundDirect && run(4)==YR_B_SET && result.count==33 &&
        result.actions[32].target.id==33,"F026 direct 33");
    rows={0,256,-1};
    Verify(run(4)==YR_B_SET && result.count==256 &&
        result.actions[0].target.id==1 && result.actions[255].target.id==256 &&
        result.actions[255].action==YR_B_DIRECT && result.actions[255].damage==27,
        "F026 full ordered direct pulse");
    rows={0,257,-1};
    Verify(run(4)==YR_B_PASS && !result.actions && !result.count,"F026 oversized pulse has no prefix");
    rows={0,256,255};
    Verify(run(4)==YR_B_PASS && !result.actions && !result.count,"F026 late cursor failure atomic");
    rows={0,256,-1};
    Verify(run(5)==YR_B_SET && !result.actions && !result.count && rows.at==1,
        "F026 odd tick only checks head");
    pulse.data.pulse=saved;
    pulse.kind=YR_B_ANIM_TICK;
}
