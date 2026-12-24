// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_api.h"
#include <charconv>
#include <bit>
#include <cstdint>

namespace PhobosDisplay {
// Current/max on signed 32-bit gauges needs at most 21 columns.
// No printf locale, heap text, retained canvases or font handles.
struct Digits {
    enum { Capacity=21 };
    char text[Capacity+1]{};
    int length{};
    bool format(int value,int max,int divisor,bool timer,bool percent,bool hide) noexcept {
        length=0;
        if (value<0 || max<=0 || divisor<=0) return false;
        const auto scaled=[divisor](int n) {
            return n && n<divisor ? 1 : n/divisor;
        };
        value=scaled(value);
        max=scaled(max);
        char* cursor=text;
        const auto number=[&](int64_t v) {
            cursor=std::to_chars(cursor,text+Capacity,v).ptr;
        };
        const auto pair=[&](int n) {
            *cursor++=':';
            *cursor++=char('0'+n/10);
            *cursor++=char('0'+n%10);
        };
        if (timer) {
            if (value>=3600) {number(value/3600);pair(value/60%60);}
            else number(value/60);
            pair(value%60);
        } else if (percent) {
            number(int64_t(value)*100/max);
            *cursor++='%';
        } else {
            number(value);
            if (!hide) {*cursor++='/';number(max);}
        }
        *cursor=0;
        length=int(cursor-text);
        return true;
    }
    bool damage(int32_t loss) noexcept {
        length=0;
        if (!loss) return false;
        text[0]=loss>0 ? '-' : '+';
        const auto end=std::to_chars(text+1,text+Capacity,loss>0 ? int64_t(loss) : -int64_t(loss));
        if (end.ec!=std::errc{}) return false;
        *end.ptr=0;
        length=int(end.ptr-text);
        return true;
    }
    bool money(int64_t value) noexcept {
        length=0;
        if (!value) return false;
        text[0]=value<0 ? '-':'+';
        text[1]='$';
        const uint64_t amount=value<0 ? uint64_t(-(value+1))+1:uint64_t(value);
        const auto end=std::to_chars(text+2,text+Capacity,amount);
        if (end.ec!=std::errc{}) return false;
        *end.ptr=0;
        length=int(end.ptr-text);
        return true;
    }
    // MARKER exposes no native font in .31. A single borrowed ARGB tile
    // emits only these glyph pixels, in one canvas operation per label.
    bool paint(const YR_BRenderV1& canvas,int64_t x,int64_t y,int align,uint32_t color,bool bg,
               uint32_t shadow=0xff000000u) const noexcept {
        if (!canvas.blend || length<1 || length>Capacity) return false;
        constexpr int h=9;
        const int w=length*6+1;
        if (align==1) x-=w/2;
        if (align==2) x-=w;
        if (x<0 || y<0 || x+w>canvas.width || y+h>canvas.height) return false;
        constexpr unsigned char glyph[][7]={
            {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
            {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
            {6,8,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
            {14,17,17,15,1,2,12},{1,1,2,4,8,16,16},{0,4,4,0,4,4,0},{25,26,2,4,8,11,19},
            {0,4,4,31,4,4,0},{0,0,0,31,0,0,0},{4,15,20,14,5,30,4}
        };
        uint32_t pixels[(Capacity*6+1)*h];
        constexpr uint32_t black=0xff000000u;
        for (int n=0;n<w*h;++n) pixels[n]=bg ? black:0;
        for (int n=0;n<length;++n) {
            const char c=text[n];
            const int id=c=='/' ? 10 : c==':' ? 11 : c=='%' ? 12 : c=='+' ? 13 :
                c=='-' ? 14 : c=='$' ? 15 : c-'0';
            if (unsigned(id)>=16) return false;
            for (int row=0;row<7;++row) {
                unsigned bits=glyph[id][row];
                while (bits) {
                    const int col=std::countr_zero(bits);
                    auto* dst=pixels+(row+1)*w+n*6+5-col;
                    *dst=color;
                    dst[w+1]=shadow;
                    bits&=bits-1;
                }
            }
        }
        const YR_BRasterV1 tile{sizeof(tile),int(x),int(y),w,h,uint32_t(w*h),pixels};
        return canvas.blend(&tile)==1;
    }
};
}
