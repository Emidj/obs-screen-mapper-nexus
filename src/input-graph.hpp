// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "zones.hpp"
#include <unordered_set>
#include <map>
#include <cstring>
namespace mapper_inputs {
inline std::string effective(const mapping::Layout &layout,const mapping::Zone &zone,const std::string &general) {
    return layout.mode==mapping::Mode::Multisource&&!zone.input_uuid.empty()?zone.input_uuid:general;
}
inline std::map<std::string,bool> desired(const mapping::Layout &layout,const std::string &general) {
    std::map<std::string,bool> result;
    for(const auto &zone:layout.zones){auto uuid=effective(layout,zone,general);if(!uuid.empty())result[uuid]=result[uuid]||zone.visible;}
    return result;
}
// Traverse one level at a time: libobs full_tree itself has no visited set.
// Mapper settings and scene items include hidden dependencies as well.
inline bool safe(obs_source_t *candidate,obs_source_t *self,const std::string &original={}) {
    if(!candidate||obs_source_removed(candidate)||!(obs_source_get_output_flags(candidate)&OBS_SOURCE_VIDEO))return false;
    struct Node{obs_source_t *source;bool finish;};
    std::vector<Node> pending{{obs_source_get_ref(candidate),false}};
    std::map<obs_source_t*,int> visited;bool valid=true;size_t examined=0;
    while(!pending.empty()) {
        auto node=pending.back();pending.pop_back();auto *source=node.source;
        if(node.finish){visited[source]=2;obs_source_release(source);continue;}
        if(source==self||(!original.empty()&&original==obs_source_get_uuid(source))){valid=false;obs_source_release(source);break;}
        if(visited[source]==1){valid=false;obs_source_release(source);break;}
        if(visited[source]==2){obs_source_release(source);continue;}
        if(++examined>4096){valid=false;obs_source_release(source);break;}
        visited[source]=1;pending.push_back({source,true});
        std::vector<obs_source_t*> children;
        auto add=[](obs_source_t *,obs_source_t *child,void *data){static_cast<std::vector<obs_source_t*>*>(data)->push_back(obs_source_get_ref(child));};
        if(std::strcmp(obs_source_get_id(source),"obs_screen_mapper")==0) {
            auto *settings=obs_source_get_settings(source);auto layout=mapping::read(settings);
            for(const auto &entry:desired(layout,obs_data_get_string(settings,"input_uuid")))if(auto *child=obs_get_source_by_uuid(entry.first.c_str()))children.push_back(child);
            obs_data_release(settings);
        }else if(auto *scene=obs_source_is_group(source)?obs_group_from_source(source):obs_scene_from_source(source)) {
            obs_scene_enum_items(scene,[](obs_scene_t *,obs_sceneitem_t *item,void *data){static_cast<std::vector<obs_source_t*>*>(data)->push_back(obs_source_get_ref(obs_sceneitem_get_source(item)));return true;},&children);
        }else obs_source_enum_active_sources(source,add,&children);
        for(auto *child:children)pending.push_back({child,false});
    }
    for(auto node:pending)obs_source_release(node.source);
    return valid;
}
}
