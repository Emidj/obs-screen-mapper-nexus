// SPDX-License-Identifier: GPL-2.0-or-later
// Optional integration case: actual OBS ffmpeg_source, five different local MP4 files.
static void test_multisource_media(const QString &output,const QString &obsData){
    // OBS normally registers this directory during application startup. This
    // standalone host must do so before loading a module with delay-loaded deps.
    const auto dllDirectory=QDir::cleanPath(QDir(obsData).absoluteFilePath("../../bin/64bit"));
    check(AddDllDirectory(reinterpret_cast<LPCWSTR>(dllDirectory.utf16()))!=nullptr,"OBS dependency directory registered for isolated media test");
    const auto plugin=QDir(obsData).absoluteFilePath("../../core/obs-ffmpeg");obs_module_t *module=nullptr;
    const auto binary=QDir(plugin).filePath("obs-ffmpeg.dll").toUtf8(),data=QDir(plugin).filePath("data").toUtf8();
    check(obs_open_module(&module,binary.constData(),data.constData())==MODULE_SUCCESS&&obs_init_module(module),"actual OBS FFmpeg media module loaded in isolated host");
    std::vector<obs_source_t*> inputs;mapping::Layout layout;layout.mode=mapping::Mode::Multisource;
    for(int i=0;i<5;++i){const auto file=QDir(output).filePath(QString("multisource-media/video-%1.mp4").arg(i));check(QFile::exists(file),"distinct local MP4 fixture exists");auto *settings=obs_data_create();obs_data_set_bool(settings,"is_local_file",true);obs_data_set_string(settings,"local_file",file.toUtf8().constData());obs_data_set_bool(settings,"looping",true);obs_data_set_bool(settings,"restart_on_activate",false);obs_data_set_bool(settings,"hw_decode",false);
        auto *source=obs_source_create("ffmpeg_source",("Video "+std::string(1,char('A'+i))).c_str(),settings,nullptr);obs_data_release(settings);check(source!=nullptr,"existing OBS media source created");inputs.push_back(source);mapping::Zone zone;zone.id=std::to_string(i+1);zone.name="Video "+std::string(1,char('A'+i));zone.input_uuid=obs_source_get_uuid(source);layout.zones.push_back(zone);}
    auto *settings=obs_data_create();mapping::write(settings,layout);obs_data_set_int(settings,"canvas_width",1280);obs_data_set_int(settings,"canvas_height",720);
    auto *source=obs_source_create_private("obs_screen_mapper","Five real videos QA",settings);obs_data_release(settings);
    {
        MapperEditor editor(source);editor.show();pump(2500);editor.findChild<QTabWidget*>("zoneTabs")->setCurrentIndex(3);pump();
        bool decoded=true;for(auto *input:inputs)decoded=decoded&&obs_source_get_width(input)==320&&obs_source_get_height(input)==180;check(decoded,"five different MP4 files decoded by existing OBS sources");
        auto first=editor.preview->renderFrame();pump(600);auto second=editor.preview->renderFrame();check(!first.isNull()&&!second.isNull()&&first!=second,"five-video Multisource preview contains moving video frames");
        editor.applyEdit();pump();auto *saved=obs_source_get_settings(source);check(mapping::read(saved).zones.size()==5&&mapping::read(saved).mode==mapping::Mode::Multisource,"five real media bindings applied to one Mapper");obs_data_release(saved);
        auto screenshot=editor.grab();{QPainter painter(&screenshot);painter.drawImage(QRect(editor.preview->mapTo(&editor,QPoint()),editor.preview->size()),second);}check(screenshot.save(output+"/multisource-five-real-videos.png"),"actual five-video editor render artifact saved");editor.reject();
    }
    obs_source_release(source);pump();for(auto *input:inputs)obs_source_release(input);pump();
}
