// SPDX-License-Identifier: GPL-3.0-or-later
{
    static int calls;
    calls=0;
    const auto old=actions.loss_rules;
    actions.loss_rules=[](uint32_t d,const YR_LossRuleV1* v,uint32_t n)->int32_t {
        if (++calls<=2) {
            Verify(d==(calls==1 ? YR_LOSS_RANDOM_SEQUENCE : 0) && n==2 && v &&
                !v[0].warhead && v[0].sequence==3 && !v[0].flags &&
                v[1].warhead==2 && v[1].sequence==5 && !v[1].flags,"inherit draw and cap explicit death sequence");
        } else Verify(!d && n==3 && v && v[0].warhead==1 && v[0].flags==YR_LOSS_NO_OCCUPANTS &&
            v[1].warhead==2 && v[1].flags==YR_LOSS_NO_PASSENGERS &&
            v[2].warhead==3 && v[2].flags==YR_LOSS_NO_CREW && !v[2].sequence,"crew only, keep passengers and occupants");
        return 1;
    };
    module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,41,"ANIMAL");
    module.configure(module.user,&cfg,YR_TECHNO_INFANTRY,42,"NO_RANDOM");
    module.configure(module.user,&cfg,YR_TECHNO_UNIT,43,"TRUCK");
    module.configure(module.user,&cfg,YR_TECHNO_AIRCRAFT,44,"JET");
    module.configure(module.user,&cfg,YR_TECHNO_BUILDING,45,"HQ");
    Verify(calls==5,"victim loss binding");
    actions.loss_rules=old;
}
