// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "i18n.hpp"
#include "polygon.hpp"

namespace mapping {
struct Offset { float x=0, y=0; };
struct CurveHandles {bool enabled[2]{false,false};Offset incoming[2]{},outgoing[2]{};};
struct Mesh {
    bool enabled=false, smooth=true, soft=false, wave=false;
    int columns=4, rows=4;
    std::vector<Offset> points=std::vector<Offset>(16);
    float horizontal=0, vertical=0, radius=.35f, strength=1;
    std::string error;
    int domain=0; // 0: original canvas, 1: cropped ellipse, 2: cropped rectangle
    float center_x=.5f,center_y=.5f,axis_x=.5f,axis_y=.5f;
    std::vector<CurveHandles> curves;
};
struct Surface { std::vector<Vertex> triangles; std::string error; bool identity=false; };
inline bool validate_mesh(Mesh &mesh)
{
    mesh.error.clear();
    if(!mesh.curves.empty()&&mesh.curves.size()!=mesh.points.size()){mesh.error=mapper_i18n::text("Tiradores de curva no válidos.");return false;}
    for(const auto &curve:mesh.curves)for(int axis=0;axis<2;++axis)for(auto p:{curve.incoming[axis],curve.outgoing[axis]})if(!std::isfinite(p.x)||!std::isfinite(p.y)||std::abs(p.x)>2||std::abs(p.y)>2){mesh.error=mapper_i18n::text("Tiradores de curva no válidos.");return false;}
    if(mesh.domain<0||mesh.domain>2||!std::isfinite(mesh.center_x)||!std::isfinite(mesh.center_y)||!std::isfinite(mesh.axis_x)||!std::isfinite(mesh.axis_y)||mesh.center_x<0||mesh.center_x>1||mesh.center_y<0||mesh.center_y>1||mesh.axis_x<=0||mesh.axis_x>1||mesh.axis_y<=0||mesh.axis_y>1){mesh.error=mapper_i18n::text("Dominio de malla no válido.");return false;}
    if (mesh.columns<2 || mesh.columns>16 || mesh.rows<2 || mesh.rows>16 || mesh.points.size()!=size_t(mesh.columns*mesh.rows))
        mesh.error=mapper_i18n::text("Dimensiones o puntos de malla no válidos.");
    else if (!std::isfinite(mesh.horizontal) || !std::isfinite(mesh.vertical) || std::abs(mesh.horizontal)>.5f || std::abs(mesh.vertical)>.5f ||
        !std::isfinite(mesh.radius) || mesh.radius<0 || mesh.radius>1.5f || !std::isfinite(mesh.strength) || mesh.strength<0 || mesh.strength>1)
        mesh.error=mapper_i18n::text("Parámetros de malla no válidos.");
    else for (const auto &point:mesh.points) if (!std::isfinite(point.x) || !std::isfinite(point.y) || std::abs(point.x)>1 || std::abs(point.y)>1) {
        mesh.error=mapper_i18n::text("Desplazamientos de malla no válidos."); break;
    }
    return mesh.error.empty();
}
inline Offset mix(Offset a, Offset b,float t) { return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t}; }
inline Offset sample_control(const Mesh &mesh,int x,int y)
{
    // Linear extrapolation avoids flattening the tangent at the boundary.
    auto row=[&](int r) {
        auto get=[&](int c) { return mesh.points[size_t(r*mesh.columns+c)]; };
        if(x<0) return mix(get(0),get(1),float(x));
        if(x>=mesh.columns) return mix(get(mesh.columns-1),get(mesh.columns-2),float(mesh.columns-1-x));
        return get(x);
    };
    if(y<0) return mix(row(0),row(1),float(y));
    if(y>=mesh.rows) return mix(row(mesh.rows-1),row(mesh.rows-2),float(mesh.rows-1-y));
    return row(y);
}
inline Offset catmull(Offset a,Offset b,Offset c,Offset d,float t)
{
    auto curve=[&](float p0,float p1,float p2,float p3) { return .5f*((2*p1)+(-p0+p2)*t+(2*p0-5*p1+4*p2-p3)*t*t+(-p0+3*p1-3*p2+p3)*t*t*t); };
    return {curve(a.x,b.x,c.x,d.x),curve(a.y,b.y,c.y,d.y)};
}
inline Offset domain_anchor(const Mesh &m){return {(std::max(0.f,m.center_x-m.axis_x)+std::min(1.f,m.center_x+m.axis_x))*.5f,(std::max(0.f,m.center_y-m.axis_y)+std::min(1.f,m.center_y+m.axis_y))*.5f};}
inline double domain_radius(const Mesh &m,double dx,double dy){
    const auto a=domain_anchor(m);const double ox=(a.x-m.center_x)/m.axis_x,oy=(a.y-m.center_y)/m.axis_y,dot=ox*dx+oy*dy;
    double t=-dot+std::sqrt(std::max(0.,dot*dot+1-ox*ox-oy*oy));
    const double vx=m.axis_x*dx,vy=m.axis_y*dy;
    if(vx>1e-12)t=std::min(t,(1-a.x)/vx);else if(vx< -1e-12)t=std::min(t,-a.x/vx);
    if(vy>1e-12)t=std::min(t,(1-a.y)/vy);else if(vy< -1e-12)t=std::min(t,-a.y/vy);return std::max(t,1e-9);
}
inline Offset control_base(const Mesh &m,float u,float v){
    if(!m.domain)return {u,v};
    if(m.domain==2){const float l=std::max(0.f,m.center_x-m.axis_x),r=std::min(1.f,m.center_x+m.axis_x),t=std::max(0.f,m.center_y-m.axis_y),b=std::min(1.f,m.center_y+m.axis_y);return {l+(r-l)*u,t+(b-t)*v};}
    const double x=2*u-1,y=2*v-1,dx=x*std::sqrt(std::max(0.,1-y*y*.5)),dy=y*std::sqrt(std::max(0.,1-x*x*.5)),r=std::hypot(dx,dy);const auto a=domain_anchor(m);if(r<1e-12)return a;
    const double extent=domain_radius(m,dx/r,dy/r);return {float(a.x+dx*extent*m.axis_x),float(a.y+dy*extent*m.axis_y)};
}
inline Offset domain_parameter(const Mesh &m,float u,float v){
    if(!m.domain)return {u,v};
    if(m.domain==2){const float l=std::max(0.f,m.center_x-m.axis_x),r=std::min(1.f,m.center_x+m.axis_x),t=std::max(0.f,m.center_y-m.axis_y),b=std::min(1.f,m.center_y+m.axis_y);return {std::clamp((u-l)/std::max(r-l,1e-9f),0.f,1.f),std::clamp((v-t)/std::max(b-t,1e-9f),0.f,1.f)};}
    const auto a=domain_anchor(m);double x=(u-a.x)/m.axis_x,y=(v-a.y)/m.axis_y,r=std::hypot(x,y);if(r<1e-12)return {.5f,.5f};const double extent=domain_radius(m,x/r,y/r);x/=extent;y/=extent;r=std::hypot(x,y);if(r>1){x/=r;y/=r;}
    const double s=2+x*x-y*y,t=2-x*x+y*y,k=2*std::sqrt(2.);const double px=(std::sqrt(std::max(0.,s+k*x))-std::sqrt(std::max(0.,s-k*x)))*.5,py=(std::sqrt(std::max(0.,t+k*y))-std::sqrt(std::max(0.,t-k*y)))*.5;
    return {std::clamp(float((px+1)*.5),0.f,1.f),std::clamp(float((py+1)*.5),0.f,1.f)};
}
inline Offset legacy_displacement(const Mesh &mesh,float u,float v)
{
    const float x=u*float(mesh.columns-1), y=v*float(mesh.rows-1);
    const int ix=std::min(int(x),mesh.columns-2), iy=std::min(int(y),mesh.rows-2);
    const float tx=x-float(ix),ty=y-float(iy);
    if(!mesh.smooth) return mix(mix(sample_control(mesh,ix,iy),sample_control(mesh,ix+1,iy),tx),
        mix(sample_control(mesh,ix,iy+1),sample_control(mesh,ix+1,iy+1),tx),ty);
    Offset rows[4];
    for(int r=0;r<4;++r) rows[r]=catmull(sample_control(mesh,ix-1,iy+r-1),sample_control(mesh,ix,iy+r-1),
        sample_control(mesh,ix+1,iy+r-1),sample_control(mesh,ix+2,iy+r-1),tx);
    return catmull(rows[0],rows[1],rows[2],rows[3],ty);
}
inline Offset control_position(const Mesh &mesh,size_t point){auto base=control_base(mesh,float(point%size_t(mesh.columns))/float(mesh.columns-1),float(point/size_t(mesh.columns))/float(mesh.rows-1));return {base.x+mesh.points[point].x,base.y+mesh.points[point].y};}
inline bool curve_side_active(const Mesh &mesh,size_t point,int axis,int side){const int k=axis?int(point/size_t(mesh.columns)):int(point%size_t(mesh.columns));return side?k+1<(axis?mesh.rows:mesh.columns):k>0;}
inline void enable_curve(Mesh &mesh,size_t point,int axis,bool enabled){
    if(point>=mesh.points.size()||axis<0||axis>1)return;
    if(mesh.curves.empty())mesh.curves.resize(mesh.points.size());
    auto &curve=mesh.curves[point];if(enabled&&!curve.enabled[axis]){const auto p=control_position(mesh,point);const size_t step=axis?size_t(mesh.columns):1;const int k=axis?int(point/size_t(mesh.columns)):int(point%size_t(mesh.columns)),count=axis?mesh.rows:mesh.columns;
        auto prev=k?control_position(mesh,point-step):control_position(mesh,point+step);auto next=k+1<count?control_position(mesh,point+step):control_position(mesh,point-step);
        curve.incoming[axis]={(prev.x-p.x)*(k?1.f:-1.f)/3,(prev.y-p.y)*(k?1.f:-1.f)/3};curve.outgoing[axis]={(next.x-p.x)*(k+1<count?1.f:-1.f)/3,(next.y-p.y)*(k+1<count?1.f:-1.f)/3};}
    curve.enabled[axis]=enabled;
}
inline Offset displacement(const Mesh &mesh,float u,float v){
    auto q=domain_parameter(mesh,u,v);u=q.x;v=q.y;auto result=legacy_displacement(mesh,u,v);if(mesh.curves.empty())return result;
    const float x=u*(mesh.columns-1),y=v*(mesh.rows-1);const int ix=std::min(int(x),mesh.columns-2),iy=std::min(int(y),mesh.rows-2);const float tx=x-ix,ty=y-iy;
    auto edge=[&](int cx,int cy,int axis,float t){const size_t first=size_t(cy*mesh.columns+cx),last=first+(axis?size_t(mesh.columns):1);const auto a=control_position(mesh,first),b=control_position(mesh,last);const auto pa=mesh.points[first],pb=mesh.points[last];Offset correction{};
        for(int end=0;end<2;++end){const size_t i=end?last:first;const auto &curve=mesh.curves[i];if(!curve.enabled[axis])continue;
            const auto handle=end?curve.incoming[axis]:curve.outgoing[axis];const float sign=end?-3.f:3.f;
            Offset baseline{pb.x-pa.x,pb.y-pa.y};if(mesh.smooth){const int sx=cx+(axis?0:end),sy=cy+(axis?end:0);const auto p=sample_control(mesh,sx-(axis?0:1),sy-(axis?1:0)),n=sample_control(mesh,sx+(axis?0:1),sy+(axis?1:0));baseline={(n.x-p.x)*.5f,(n.y-p.y)*.5f};}
            const Offset expected{b.x-a.x-(pb.x-pa.x),b.y-a.y-(pb.y-pa.y)};const float weight=end?t*t*(t-1):t*(t-1)*(t-1);
            correction.x+=weight*(sign*handle.x-expected.x-baseline.x);correction.y+=weight*(sign*handle.y-expected.y-baseline.y);}
        return correction;};
    const auto dx=mix(edge(ix,iy,0,tx),edge(ix,iy+1,0,tx),ty),dy=mix(edge(ix,iy,1,ty),edge(ix+1,iy,1,ty),tx);result.x+=dx.x+dy.x;result.y+=dx.y+dy.y;return result;
}
inline Vertex deform(const Mesh &mesh,Vertex p)
{
    p.mask_x=p.x; p.mask_y=p.y;
    const auto offset=displacement(mesh,p.x,p.y);
    auto profile=[&](float t) { return mesh.wave ? std::sin(6.28318530718f*t) : 4*t*(1-t); };
    const float dx=mesh.vertical*profile(p.y),dy=mesh.horizontal*profile(p.x);
    p.x+=offset.x+dx; p.y+=offset.y+dy;
    return p;
}
inline void resize_mesh(Mesh &mesh,int columns,int rows)
{
    columns=std::clamp(columns,2,16); rows=std::clamp(rows,2,16);
    if(mesh.columns==columns && mesh.rows==rows) return;
    std::vector<Offset> points;
    const bool valid=validate_mesh(mesh);
    for(int y=0;y<rows;++y) for(int x=0;x<columns;++x) {
        const auto base=control_base(mesh,float(x)/float(columns-1),float(y)/float(rows-1));auto point=valid ? displacement(mesh,base.x,base.y) : Offset{};
        point.x=std::clamp(point.x,-1.0f,1.0f); point.y=std::clamp(point.y,-1.0f,1.0f);
        points.push_back(point);
    }
    mesh.columns=columns; mesh.rows=rows; mesh.points=std::move(points);mesh.curves.clear(); validate_mesh(mesh);
}
inline void move_control(Mesh &mesh,size_t selected,float dx,float dy)
{
    if(!validate_mesh(mesh) || selected>=mesh.points.size() || !std::isfinite(dx) || !std::isfinite(dy)) return;
    const auto base=control_base(mesh,float(selected%size_t(mesh.columns))/float(mesh.columns-1),float(selected/size_t(mesh.columns))/float(mesh.rows-1));const float x=base.x,y=base.y;
    for(size_t i=0;i<mesh.points.size();++i) {
        float weight=i==selected ? 1.0f:0.0f;
        if(mesh.soft && mesh.radius>0) {
            const auto current=control_base(mesh,float(i%size_t(mesh.columns))/float(mesh.columns-1),float(i/size_t(mesh.columns))/float(mesh.rows-1));const float distance=std::hypot(current.x-x,current.y-y);
            const float t=std::clamp(distance/mesh.radius,0.0f,1.0f);
            weight=(1-3*t*t+2*t*t*t)*mesh.strength;
        } else if(mesh.soft) weight*=mesh.strength;
        mesh.points[i].x=std::clamp(mesh.points[i].x+dx*weight,-1.0f,1.0f);
        mesh.points[i].y=std::clamp(mesh.points[i].y+dy*weight,-1.0f,1.0f);
    }
}
inline Surface compile_surface(Mesh &mesh,const Polygon &polygon)
{
    Surface result;
    if(!mesh.enabled) return result;
    if(!validate_mesh(mesh)) { result.error=mesh.error; return result; }
    result.identity=mesh.horizontal==0&&mesh.vertical==0&&std::all_of(mesh.points.begin(),mesh.points.end(),[](Offset p){return p.x==0&&p.y==0;});
    if(result.identity)for(size_t i=0;i<mesh.curves.size();++i)for(int axis=0;axis<2;++axis)if(mesh.curves[i].enabled[axis]){const int k=axis?int(i/size_t(mesh.columns)):int(i%size_t(mesh.columns)),count=axis?mesh.rows:mesh.columns;const size_t step=axis?size_t(mesh.columns):1;const auto p=control_position(mesh,i);for(int side=0;side<2;++side)if(side?k+1<count:k>0){const auto q=control_position(mesh,side?i+step:i-step),h=side?mesh.curves[i].outgoing[axis]:mesh.curves[i].incoming[axis];if(std::abs(h.x-(q.x-p.x)/3)>1e-7||std::abs(h.y-(q.y-p.y)/3)>1e-7)result.identity=false;}}
    Polygon base=polygon;
    if(!base.enabled) { base=Polygon{}; base.enabled=true; }
    compile_polygon(base);
    if(!base.error.empty()) { result.error=base.error; return result; }
    // Sample the adapted domain itself, not unrelated diagonals through the
    // original source. Otherwise the mask cuts interpolated triangles between
    // control rows and the rendered edge disagrees with the editor's curve.
    if(mesh.domain!=1) {
        std::vector<float> xs{0,1},ys{0,1};
        const int nx=(mesh.columns-1)*8,ny=(mesh.rows-1)*8;
        for(int i=0;i<=nx;++i)xs.push_back(control_base(mesh,float(i)/nx,0).x);
        for(int i=0;i<=ny;++i)ys.push_back(control_base(mesh,0,float(i)/ny).y);
        auto unique=[](std::vector<float> &v){std::sort(v.begin(),v.end());v.erase(std::unique(v.begin(),v.end(),[](float a,float b){return std::abs(a-b)<1e-7f;}),v.end());};unique(xs);unique(ys);
        auto emit_patch_triangle=[&](Vertex a,Vertex b,Vertex c){
            const double area=cross(a,b,c);
            auto length2=[](Vertex p,Vertex q){return double(p.x-q.x)*(p.x-q.x)+double(p.y-q.y)*(p.y-q.y);};
            // Polygon clipping can create duplicate vertices and rounding slivers.
            if(area<=std::max(1e-9,1e-5*std::max({length2(a,b),length2(b,c),length2(c,a)})))return;
            a=deform(mesh,a);b=deform(mesh,b);c=deform(mesh,c);
            if(cross(a,b,c)<=area*1e-5){result.error=mapper_i18n::text("La deformación invierte o colapsa caras. Reduce el desplazamiento o la curvatura.");return;}
            result.triangles.insert(result.triangles.end(),{a,b,c});
        };
        auto cell=[&](Vertex a,Vertex b,Vertex c){
            if(!polygon.enabled){emit_patch_triangle(a,b,c);return;}
            // Clip each polygon triangle to this grid triangle, retaining its UVs.
            for(size_t k=0;k<base.triangles.size();k+=3){std::vector<Vertex> clipped{base.vertices[base.triangles[k]],base.vertices[base.triangles[k+1]],base.vertices[base.triangles[k+2]]};
                const Vertex edges[]{a,b,c};
                for(int edge=0;edge<3&&!clipped.empty();++edge){std::vector<Vertex> next;const auto p=edges[edge],q=edges[(edge+1)%3];auto prev=clipped.back();double dp=cross(p,q,prev);
                    for(auto cur:clipped){const double dc=cross(p,q,cur);if((dp>=0)!=(dc>=0)){const float t=float(dp/(dp-dc));next.push_back({prev.x+(cur.x-prev.x)*t,prev.y+(cur.y-prev.y)*t,prev.u+(cur.u-prev.u)*t,prev.v+(cur.v-prev.v)*t});}if(dc>=0)next.push_back(cur);prev=cur;dp=dc;}clipped=std::move(next);}
                if(clipped.size()>2){if(cross(clipped[0],clipped[1],clipped[2])<0)std::reverse(clipped.begin(),clipped.end());for(size_t i=1;i+1<clipped.size();++i)emit_patch_triangle(clipped[0],clipped[i],clipped[i+1]);}
            }
        };
        for(size_t y=1;y<ys.size()&&result.error.empty();++y)for(size_t x=1;x<xs.size()&&result.error.empty();++x){const float l=xs[x-1],r=xs[x],t=ys[y-1],b=ys[y];cell({l,t,l,t},{r,t,r,t},{r,b,r,b});cell({l,t,l,t},{r,b,r,b},{l,b,l,b});}
        if(!result.error.empty())result.triangles.clear();return result;
    }
    const int subdivisions=std::clamp(std::max(mesh.columns-1,mesh.rows-1)*8,16,128);
    for(size_t triangle=0;triangle<base.triangles.size();triangle+=3) {
        const auto a=base.vertices[base.triangles[triangle]], b=base.vertices[base.triangles[triangle+1]], c=base.vertices[base.triangles[triangle+2]];
        const double orientation=cross(a,b,c)>0?1:-1;
        auto sample=[&](int i,int j) {
            const float s=float(i)/subdivisions,t=float(j)/subdivisions;
            return deform(mesh,{a.x+(b.x-a.x)*s+(c.x-a.x)*t,a.y+(b.y-a.y)*s+(c.y-a.y)*t,
                a.u+(b.u-a.u)*s+(c.u-a.u)*t,a.v+(b.v-a.v)*s+(c.v-a.v)*t});
        };
        auto emit_triangle=[&](Vertex p,Vertex q,Vertex r) {
            if(orientation*cross(p,q,r)<=1e-10) return false;
            result.triangles.insert(result.triangles.end(),{p,q,r}); return true;
        };
        for(int i=0;i<subdivisions;++i) for(int j=0;j<subdivisions-i;++j) {
            const auto p=sample(i,j),q=sample(i+1,j),r=sample(i,j+1);
            if(!emit_triangle(p,q,r) || (i+j<subdivisions-1 && !emit_triangle(q,sample(i+1,j+1),r))) {
                result.triangles.clear(); result.error=mapper_i18n::text("La deformación invierte o colapsa caras. Reduce el desplazamiento o la curvatura.");
                return result;
            }
        }
    }
    return result;
}
}
