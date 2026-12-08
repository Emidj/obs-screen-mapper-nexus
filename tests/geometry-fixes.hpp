// SPDX-License-Identifier: GPL-2.0-or-later
#include "../src/visible-region.hpp"
static void test_geometry_fixes(obs_source_t *input){
    mapping::Zone zone;zone.mask.kind=2;zone.mask.width=.6f;zone.mask.height=.4f;zone.transform.pinned=true;
    auto b=mapping::visible_region(zone);check(std::abs(b.x-.2f)<1e-6&&std::abs(b.y-.3f)<1e-6,"perspective controls use active rectangle mask bounds");
    auto before=zone;check(mapping::move_visible_corner(zone,0,.03f,.02f,1920,1080),"cropped perspective corner can be repositioned");
    bool fixed=true;for(size_t i=0;i<4;++i){auto p=mapping::perspective_control(before,i);auto q=mapping::project(zone.transform,0,0,1,1,p.x,p.y,1920,1080);fixed=fixed&&std::abs(q.x-p.x-(i==0?.03f:0))<1e-4&&std::abs(q.y-p.y-(i==0?.02f:0))<1e-4;}check(fixed,"moving visible corner keeps other visible corners fixed");
    zone=before;zone.transform.rx=12;zone.transform.ry=18;check(mapping::move_visible_corner(zone,2,-.01f,.01f,1920,1080),"cropped corner solver supports combined 3D perspective");
    zone.mask.invert=true;b=mapping::visible_region(zone);check(b.x==0&&b.w==1,"inverted mask keeps full visible outer extent");
    auto *settings=obs_data_create();obs_data_set_int(settings,"canvas_width",64);obs_data_set_int(settings,"canvas_height",64);obs_data_set_string(settings,"input_uuid",obs_source_get_uuid(input));
    mapping::Layout layout;layout.mode=mapping::Mode::Repeat;layout.automatic=false;zone=mapping::Zone{};zone.id="aa";zone.name="AA";zone.destination={.13f,.19f,.6f,.53f};zone.transform.rz=17;layout.zones.push_back(zone);mapping::write(settings,layout);
    auto *source=obs_source_create_private("obs_screen_mapper","Antialiasing correction QA",settings);auto hard=capture(source);
    layout.antialiasing=2;mapping::write(settings,layout);obs_source_update(source,settings);std::this_thread::sleep_for(std::chrono::milliseconds(150));auto smooth=capture(source);
    int hardEdges=0,smoothEdges=0;bool premultiplied=true;for(size_t i=0;i<smooth.size();i+=4){if(hard[i+3]>1&&hard[i+3]<126)++hardEdges;if(smooth[i+3]>1&&smooth[i+3]<126)++smoothEdges;premultiplied=premultiplied&&std::abs(int(smooth[i])*2-int(smooth[i+3]))<=3;}
    check(smoothEdges>hardEdges&&smoothEdges>20,"GPU 2x antialiasing creates partially covered edge pixels");check(premultiplied,"edge antialiasing preserves premultiplied transparent alpha");
    auto *roundtrip=obs_data_create_from_json(obs_data_get_json(settings));check(mapping::read(roundtrip).antialiasing==2,"antialiasing setting persists through JSON");obs_data_release(roundtrip);
    layout.antialiasing=1;auto &z=layout.zones[0];z.destination={0,0,1,1};z.transform={};z.mask.kind=2;z.mask.width=.54f;z.mask.height=.42f;z.mesh.enabled=true;z.mesh.smooth=false;z.mesh.domain=2;z.mesh.axis_x=.27f;z.mesh.axis_y=.21f;mapping::resize_mesh(z.mesh,2,2);
    auto render=[&](){mapping::write(settings,layout);obs_source_update(source,settings);std::this_thread::sleep_for(std::chrono::milliseconds(150));return capture(source);};auto straight=render();mapping::enable_curve(z.mesh,2,0,true);z.mesh.curves[2].outgoing[0].y=-.12f;auto curved=render();int difference=0;for(size_t i=3;i<curved.size();i+=4)if(curved[i]!=straight[i])++difference;check(difference>20,"mesh tangent changes actual GPU video silhouette, not only editor handles");
    z.mesh.curves.clear();z.mesh.points[3]={-.08f,-.15f};auto moved=render();bool bounded=true;int checked=0;for(int x=20;x<43;++x){const float t=((x+.5f)/64-.23f)/(.54f-.08f);if(t<0||t>1)continue;const float edge=.71f-.15f*t;for(int y=int(std::ceil(edge*64+1));y<52;++y){bounded=bounded&&moved[(y*64+x)*4+3]==0;++checked;}}check(bounded&&checked>100,"moved cropped mesh vertices keep video inside the straight visible boundary");
    obs_source_release(source);obs_data_release(settings);
}
