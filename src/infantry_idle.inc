// SPDX-License-Identifier: GPL-3.0-or-later
// Mix Ext/Infantry/Hooks.cpp:333. Random_Animate already computes the
// global bounds. Override only a valid per-type range, before its one draw.
void BindIdle(State& s,const Rules& c,int index) noexcept try {
    if (!s.idleBound) return;
    YR_RateV1 rate{};
    const auto result=YRpp::Ini::Read<96>(c.ini,c.section,"IdleActionFrequency",YR_INI_RULES,YR_INI_MAP,
        [&](std::string_view text) {
            const auto split=text.find(',');
            double low{},high{};
            if (split==text.npos) {
                double scale{};
                if (!Text::ParseReal(text,scale) || !std::isfinite(scale) || scale<0 || scale>INT_MAX/1800.) return false;
                low=scale*450.;high=scale*1800.;
                if (high>INT_MAX) return false;
            } else {
                int32_t a{},b{};
                if (!YRpp::Ini::Integer(text.substr(0,split),a) ||
                    !YRpp::Ini::Integer(text.substr(split+1),b) || a<0 || b<0) return false;
                low=(std::min)(a,b);high=(std::max)(a,b);
            }
            rate={std::bit_cast<uint64_t>(low),std::bit_cast<uint64_t>(high)};
            return true;
        });
    if (result==Result::Applied) s.idleRates.insert_or_assign(index,rate);
    else s.idleRates.erase(index);
} catch (...) {s.idleRates.erase(index);}
