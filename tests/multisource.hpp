// SPDX-License-Identifier: GPL-2.0-or-later
// Included by gpu.cpp, using its isolated libobs/D3D11 capture helpers.
#include <array>
#include "../src/input-graph.hpp"
static std::array<std::atomic<unsigned>,16> multi_calls{};
static void test_multisource(obs_source_t *mapper)
{
    obs_source_info info{};info.id="mapper_multisource_fixture";info.type=OBS_SOURCE_TYPE_INPUT;info.output_flags=OBS_SOURCE_VIDEO|OBS_SOURCE_CUSTOM_DRAW;
    info.get_name=fixture_name;info.create=[](obs_data_t *settings,obs_source_t*)->void*{return new int(int(obs_data_get_int(settings,"index")));};
    info.destroy=[](void *data){delete static_cast<int*>(data);};info.get_width=fixture_width;info.get_height=fixture_height;
    info.video_render=[](void *data,gs_effect_t*){int i=*static_cast<int*>(data);++multi_calls[size_t(i)];vec4 color;vec4_set(&color,float(i+1)/20,0,0,1);auto *effect=obs_get_base_effect(OBS_EFFECT_SOLID);gs_effect_set_vec4(gs_effect_get_param_by_name(effect,"color"),&color);while(gs_effect_loop(effect,"Solid"))gs_draw_sprite(nullptr,0,32,16);};
    obs_register_source(&info);
    auto *current=obs_source_get_settings(mapper);auto *saved=obs_data_create_from_json(obs_data_get_json(current));obs_data_release(current);
    auto *settings=obs_data_create_from_json(obs_data_get_json(saved));
    std::vector<obs_source_t*> inputs;for(int i=0;i<16;++i){auto *config=obs_data_create();obs_data_set_int(config,"index",i);inputs.push_back(obs_source_create(info.id,("Multisource "+std::to_string(i)).c_str(),config,nullptr));obs_data_release(config);}
    mapping::Layout layout;layout.mode=mapping::Mode::Multisource;
    auto publish=[&]{mapping::arrange(layout);mapping::write(settings,layout);obs_source_update(mapper,settings);std::this_thread::sleep_for(std::chrono::milliseconds(120));};
    for(int count:{1,4,5,8,16}){
        layout.zones.clear();for(int i=0;i<count;++i){mapping::Zone zone;zone.id=std::to_string(i+1);zone.input_uuid=obs_source_get_uuid(inputs[size_t(i)]);zone.uv={.1f,.2f,.3f,.4f};layout.zones.push_back(zone);}
        obs_data_set_string(settings,"input_uuid","");publish();
        check(children(mapper)==count,"Multisource resolves distinct inputs without a general source");
        auto before=std::vector<unsigned>();for(int i=0;i<count;++i)before.push_back(multi_calls[size_t(i)].load());
        auto image=capture(mapper);bool correct=true;for(int i=0;i<count;++i){correct=correct&&multi_calls[size_t(i)]==before[size_t(i)]+1;correct=correct&&color_at(image,int((i+.5)*64/count),32,int((i+1)*255/20.0+.5),0,0,255);}
        check(correct,"each independent input captured once and rendered into its own zone");
        if(count==16){auto *properties=obs_source_properties(mapper);auto *config=obs_source_get_settings(mapper);obs_properties_apply_settings(properties,config);check(std::string(obs_property_description(obs_properties_get(properties,"multisource_status"))).find("8")!=std::string::npos,"more than eight distinct inputs produce an interface-only warning");obs_data_release(config);obs_properties_destroy(properties);}
    }
    layout.zones.resize(2);layout.automatic=false;layout.zones[0].destination={};layout.zones[1].destination={};layout.zones[1].mask.kind=1;publish();
    auto composite=capture(mapper);check(color_at(composite,1,1,13,0,0,255)&&color_at(composite,32,32,26,0,0,255),"independent mask preserves composition order across distinct inputs");
    layout.zones[1].mask.kind=0;layout.zones[1].transform.x=.5f;publish();composite=capture(mapper);check(color_at(composite,16,32,13,0,0,255)&&color_at(composite,48,32,26,0,0,255),"per-zone transform moves only its assigned input");
    layout.automatic=true;layout.zones.clear();for(int i=0;i<5;++i){mapping::Zone zone;zone.id=std::to_string(i+1);zone.uv={.1f,.2f,.3f,.4f};layout.zones.push_back(zone);}
    layout.zones.resize(5);for(auto &zone:layout.zones)zone.input_uuid=obs_source_get_uuid(inputs[0]);publish();
    auto before=multi_calls[0].load();capture(mapper);check(multi_calls[0]==before+1&&children(mapper)==1,"shared input deduplicated across five zones");
    // Stored Custom UV is untouched by full-frame Multisource.
    check(mapping::source_uv(layout,0).w==1&&layout.zones[0].uv.w==.3f,"Multisource uses full UV without overwriting Custom crop");
    obs_data_set_string(settings,"input_uuid",obs_source_get_uuid(inputs[1]));layout.zones[0].input_uuid.clear();publish();
    check(children(mapper)==2,"inherited and explicit inputs are deduplicated by effective UUID");
    layout.mode=mapping::Mode::Repeat;publish();before=multi_calls[0].load();auto image=capture(mapper);
    check(children(mapper)==1&&multi_calls[0]==before&&color_at(image,32,32,26,0,0,255),"legacy mode ignores and deactivates stored overrides");
    layout.mode=mapping::Mode::Multisource;publish();check(children(mapper)==2&&layout.zones[0].uv.w==.3f,"mode roundtrip restores assignments and Custom crop");
    auto *scene=obs_scene_create("Multisource cycle scene");layout.zones[3].input_uuid=obs_source_get_uuid(obs_scene_get_source(scene));layout.zones[3].visible=false;publish();
    check(obs_scene_add(scene,mapper)==nullptr,"hidden scene binding prevents a latent scene-to-Mapper cycle");
    layout.zones[3].input_uuid=obs_source_get_uuid(inputs[0]);publish();auto *sceneItem=obs_scene_add(scene,mapper);check(sceneItem!=nullptr,"scene may contain Mapper once dependency is removed");
    layout.zones[3].input_uuid=obs_source_get_uuid(obs_scene_get_source(scene));publish();check(!mapper_inputs::safe(obs_scene_get_source(scene),mapper)&&children(mapper)==2,"existing containing scene rejected even for a hidden zone");
    layout.zones[3].input_uuid=obs_source_get_uuid(inputs[0]);publish();obs_sceneitem_remove(sceneItem);obs_scene_release(scene);
    auto *privateConfig=obs_data_create();obs_data_set_string(privateConfig,"input_uuid",obs_source_get_uuid(mapper));obs_data_set_string(privateConfig,"_mapper_original_uuid",obs_source_get_uuid(mapper));auto *draft=obs_source_create_private("obs_screen_mapper","Multisource cycle draft",privateConfig);obs_data_release(privateConfig);check(children(draft)==0,"private editor draft cannot reference original Mapper");obs_source_release(draft);
    auto *chainC=obs_source_create("obs_screen_mapper","Cycle C",nullptr,nullptr);auto *chainSettings=obs_data_create();obs_data_set_string(chainSettings,"input_uuid",obs_source_get_uuid(chainC));auto *chainB=obs_source_create("obs_screen_mapper","Cycle B",chainSettings,nullptr);obs_data_release(chainSettings);
    layout.zones[3].input_uuid=obs_source_get_uuid(chainB);publish();check(children(mapper)==4,"hidden multi-Mapper dependency chain remains enumerable when valid");
    chainSettings=obs_data_create();obs_data_set_string(chainSettings,"input_uuid",obs_source_get_uuid(mapper));obs_source_update(chainC,chainSettings);obs_data_release(chainSettings);std::this_thread::sleep_for(std::chrono::milliseconds(1300));
    check(children(mapper)==2&&!mapper_inputs::safe(chainB,mapper),"periodic validation suspends a three-Mapper cycle introduced after binding");
    layout.zones[3].input_uuid=obs_source_get_uuid(inputs[0]);publish();obs_source_release(chainB);obs_source_release(chainC);
    // Invisible configured dependencies are enumerated, never activated or captured.
    obs_source_inc_showing(mapper);for(size_t i=1;i<layout.zones.size();++i)layout.zones[i].visible=false;publish();
    check(!obs_source_showing(inputs[0])&&obs_source_showing(inputs[1]),"hiding last user releases source showing while inherited source remains showing");
    before=multi_calls[0].load();capture(mapper);check(multi_calls[0]==before,"hidden-only input never captured");
    layout.zones[1].input_uuid=obs_source_get_uuid(mapper);publish();check(children(mapper)==2,"hidden self-cycle rejected while other configured hidden input is retained");
    layout.zones[1].input_uuid=obs_source_get_uuid(inputs[0]);layout.zones[1].visible=true;publish();
    obs_source_set_name(inputs[0],"Renamed independent input");check(children(mapper)==2,"independent binding survives rename");
    obs_source_remove(inputs[0]);std::this_thread::sleep_for(std::chrono::milliseconds(150));image=capture(mapper);
    check(color_at(image,19,32,0,0,0,0)&&color_at(image,6,32,26,0,0,255),"removed override is transparent without blocking another input");
    auto *replacement=obs_source_create(info.id,"Renamed independent input",nullptr,nullptr);publish();check(children(mapper)==1,"same-name replacement is never substituted for missing UUID");obs_source_release(replacement);
    auto *roundtrip=obs_save_source(mapper);auto *loaded=obs_load_source(roundtrip);auto *loadedSettings=obs_source_get_settings(loaded);
    auto restored=mapping::read(loadedSettings);check(restored.mode==mapping::Mode::Multisource&&restored.zones[1].input_uuid==layout.zones[1].input_uuid&&obs_data_get_int(loadedSettings,"mapping_schema")==9,"schema 9 OBS roundtrip retains unresolved per-zone UUID");obs_data_release(loadedSettings);obs_source_release(loaded);obs_data_release(roundtrip);
    obs_source_dec_showing(mapper);obs_source_update(mapper,saved);std::this_thread::sleep_for(std::chrono::milliseconds(150));
    for(auto *input:inputs){check(!obs_source_showing(input),"independent source showing balanced after disconnect");obs_source_release(input);}
    obs_data_release(settings);obs_data_release(saved);
}
