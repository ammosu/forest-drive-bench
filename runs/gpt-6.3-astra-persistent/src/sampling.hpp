#pragma once
#include "math.hpp"
#include <bit>

namespace sampling {
// 16 維二進位 Sobol 數位序列。方向向量以低位在前的形式存入 GPU，
// 每個像素以自己的巢狀排列打散低位後再翻轉成高位。
constexpr int N=16;
using Point=array<uint,N>;
struct Polynomial{
    int degree;
    uint a;
    array<uint,6> m;
};
constexpr Polynomial poly[N-1]={
    {1,0,{1}},
    {2,1,{1,3}},
    {3,1,{1,3,1}},
    {3,2,{1,1,1}},
    {4,1,{1,1,3,3}},
    {4,4,{1,3,5,13}},
    {5,2,{1,1,5,5,17}},
    {5,4,{1,1,5,5,5}},
    {5,7,{1,1,7,11,19}},
    {5,11,{1,1,5,1,1}},
    {5,13,{1,1,1,3,11}},
    {5,14,{1,3,5,5,31}},
    {6,1,{1,3,3,9,7,49}},
    {6,13,{1,1,1,15,21,21}},
    {6,16,{1,3,1,13,27,49}}
};
constexpr uint reverse(uint x){
    x=(x>>16)|(x<<16);
    x=((x>>8)&0x00ff00ffu)|((x&0x00ff00ffu)<<8);
    x=((x>>4)&0x0f0f0f0fu)|((x&0x0f0f0f0fu)<<4);
    x=((x>>2)&0x33333333u)|((x&0x33333333u)<<2);
    return ((x>>1)&0x55555555u)|((x&0x55555555u)<<1);
}
inline vector<Point> make(int count){
    array<Point,32> dirs{};
    for(int i=0;i<32;i++)dirs[i][0]=1u<<i;
    for(int d=1;d<N;d++){
        auto [degree,a,m]=poly[d-1];
        for(int i=0;i<32;i++){
            if(i<degree)dirs[i][d]=reverse(m[i]<<(31-i));
            else{
                uint w=dirs[i-degree][d];
                w^=w<<degree;
                for(int k=1;k<degree;k++)if((a>>(degree-1-k))&1)w^=dirs[i-k][d];
                dirs[i][d]=w;
            }
        }
    }
    vector<Point> data(count);
    for(int i=1;i<count;i++){
        int j=std::countr_zero(uint(i));
        for(int d=0;d<N;d++)data[i][d]=data[i-1][d]^dirs[j][d];
    }
    return data;
}
}
