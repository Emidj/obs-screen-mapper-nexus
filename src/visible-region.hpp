// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "zones.hpp"
namespace mapping {
inline Rect visible_region(const Zone &zone){
    const auto &m=zone.mask;Rect result;
    if(m.kind&&m.strength>=1&&!m.invert){
        if(m.kind==1||m.kind==2){const float factor=m.kind==1?m.radius:.5f;const float l=std::clamp(m.center_x-m.width*factor,0.f,1.f),r=std::clamp(m.center_x+m.width*factor,0.f,1.f),t=std::clamp(m.center_y-m.height*factor,0.f,1.f),b=std::clamp(m.center_y+m.height*factor,0.f,1.f);result={l,t,r-l,b-t};}
        else if(m.kind==3&&m.resource){const auto b=m.resource->bounds[m.luminance?1:0];result={b[0],b[1],b[2],b[3]};}}
    if(zone.polygon.enabled&&!zone.polygon.vertices.empty()){float l=1,r=0,t=1,b=0;for(auto p:zone.polygon.vertices){l=std::min(l,p.x);r=std::max(r,p.x);t=std::min(t,p.y);b=std::max(b,p.y);}const float right=std::min(result.x+result.w,r),bottom=std::min(result.y+result.h,b);result.x=std::max(result.x,l);result.y=std::max(result.y,t);result.w=std::max(0.f,right-result.x);result.h=std::max(0.f,bottom-result.y);}
    return result;
}
inline Vertex perspective_control(const Zone &zone,size_t point){const auto b=visible_region(zone);Vertex p{b.x+(point==1||point==2?b.w:0),b.y+(point>=2?b.h:0),0,0};if(zone.mesh.enabled&&zone.mesh.error.empty())p=deform(zone.mesh,p);return p;}
inline bool move_visible_corner(Zone &zone,size_t selected,float dx,float dy,float width,float height){
    if(selected>=4||!valid_transform(zone.transform))return false;
    const auto bounds=visible_region(zone);if(bounds.w<1e-5f||bounds.h<1e-5f)return false;
    std::array<Vertex,4> controls;for(size_t i=0;i<4;++i)controls[i]=perspective_control(zone,i);
    auto sample=[&](const Transform &t,size_t i){const auto p=controls[i];const auto d=zone.destination;return project(t,d.x,d.y,d.w,d.h,p.x,p.y,width,height);};
    std::array<Projected,4> targets;for(size_t i=0;i<4;++i){targets[i]=sample(zone.transform,i);if(!targets[i].visible)return false;}targets[selected].x+=dx;targets[selected].y+=dy;
    Transform candidate=zone.transform;
    for(int iteration=0;iteration<5;++iteration){double a[8][9]{};double error=0;
        for(size_t i=0;i<4;++i){auto p=sample(candidate,i);if(!p.visible)return false;a[i*2][8]=targets[i].x-p.x;a[i*2+1][8]=targets[i].y-p.y;error+=std::abs(a[i*2][8])+std::abs(a[i*2+1][8]);}
        if(error<2e-6){zone.transform=candidate;return true;}
        for(int k=0;k<8;++k){auto shifted=candidate;const float eps=.0001f;(k%2?shifted.corners[size_t(k/2)].y:shifted.corners[size_t(k/2)].x)+=eps;for(size_t i=0;i<4;++i){auto base=sample(candidate,i),p=sample(shifted,i);if(!p.visible)return false;a[i*2][k]=(p.x-base.x)/eps;a[i*2+1][k]=(p.y-base.y)/eps;}}
        for(int col=0;col<8;++col){int pivot=col;for(int row=col+1;row<8;++row)if(std::abs(a[row][col])>std::abs(a[pivot][col]))pivot=row;if(std::abs(a[pivot][col])<1e-9)return false;for(int k=col;k<9;++k)std::swap(a[col][k],a[pivot][k]);const auto divisor=a[col][col];for(int k=col;k<9;++k)a[col][k]/=divisor;for(int row=0;row<8;++row)if(row!=col){const auto factor=a[row][col];for(int k=col;k<9;++k)a[row][k]-=factor*a[col][k];}}
        for(int k=0;k<8;++k)(k%2?candidate.corners[size_t(k/2)].y:candidate.corners[size_t(k/2)].x)+=float(a[k][8]);if(!valid_transform(candidate))return false;
    }
    double error=0;for(size_t i=0;i<4;++i){auto p=sample(candidate,i);error+=std::abs(p.x-targets[i].x)+std::abs(p.y-targets[i].y);}if(error>1e-4)return false;zone.transform=candidate;return true;
}
}
