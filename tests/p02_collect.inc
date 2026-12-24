// SPDX-License-Identifier: GPL-3.0-or-later
{
    auto collect=econ;
    collect.kind=YR_B_ECON_COLLECT;
    collect.actor=miner.actor;
    collect.owner.generation=miner.actor.generation;
    collect.current=collect.original=-1;
    auto probe=[&](int bits,int expected) {
        YR_BReplyV1 output{sizeof(output),-123};
        collect.instance=bits;
        const int code=air[46](module.user,&collect,&output);
        return expected<0 ? code==YR_B_PASS && output.value==-123 :
            code==YR_B_SET && output.value==expected;
    };
    Verify(probe(0,0) && probe(1,0) && probe(2,0) && probe(3,0),"F027 barren or immature tile");
    Verify(probe(4,0) && probe(5,1) && probe(6,0) && probe(7,1),"F027 ore including dual-role");
    Verify(probe(8,0) && probe(9,0) && probe(10,2) && probe(11,2),"F027 mature veins including dual-role");
    Verify(probe(15,-1) && probe(23,-1),"F027 contradictory or unknown facts preserve native result");
    ++collect.owner.generation;
    Verify(probe(7,-1),"F027 stale owner");
    --collect.owner.generation;
    collect.current=0;
    Verify(probe(7,-1),"F027 preserve prior veto");
    collect.current=-1;collect.actor.kind=YR_TECHNO_INFANTRY;
    Verify(probe(11,-1),"F027 vehicle types only");
}
