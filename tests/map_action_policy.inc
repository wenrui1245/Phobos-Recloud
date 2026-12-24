// SPDX-License-Identifier: GPL-3.0-or-later
{
    Verify(animAction && buildAction,"map action subscriptions");
    YR_BEventV1 e{sizeof(e)};
    e.stage=YR_B_ANIM_ACTION;
    e.data.action={YR_B_ACTION_ID,41,0,INT_MAX,4,1};
    YR_BReplyV1 result{sizeof(result)};
    const auto anim=[&]() {return animAction(module.user,&e,&result);};
    Verify(anim()==YR_B_SET && result.value==1,"inert default and high waypoint");
    e.data.action.parameter=1;
    Verify(anim()==YR_B_SET && result.value==0,"interactive animation");
    e.data.action.parameter=-1;
    Verify(anim()==YR_B_SET && result.value==0,"nonzero parameter");
    e.stage=YR_B_BUILD_ACTION;
    const auto build=[&]() {return buildAction(module.user,&e,&result);};
    Verify(build()==YR_B_PASS,"do not redirect action 41");
    e.data.action.number=125;
    Verify(build()==YR_B_SET && result.value,"construction with deprecated negative param");
    e.data.action.parameter=1;
    Verify(build()==YR_B_SET && result.value,"deprecated flag does not suppress construction");
    e.type_index=-1;
    Verify(build()==YR_B_PASS,"invalid type");
    e.type_index=0;--result.struct_size;
    Verify(build()==YR_B_PASS && !word(module.user),"truncated reply");
}
