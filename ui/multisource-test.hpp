// SPDX-License-Identifier: GPL-2.0-or-later
static void test_multisource_editor(const QString &output){
    std::vector<obs_source_t*> inputs;for(int i=0;i<5;++i)inputs.push_back(obs_source_create("mapper_editor_fixture",("Zone input "+std::to_string(i)).c_str(),nullptr,nullptr));
    auto *config=obs_data_create();mapping::Layout layout;layout.mode=mapping::Mode::Custom;
    for(int i=0;i<5;++i){mapping::Zone zone;zone.id=std::to_string(i+1);zone.name="Screen "+zone.id;zone.uv={.1f,.2f,.3f,.4f};layout.zones.push_back(zone);}mapping::write(config,layout);
    auto *source=obs_source_create_private("obs_screen_mapper","Multisource editor QA",config);obs_data_release(config);
    {
        MapperEditor editor(source);editor.show();pump();auto *mode=editor.findChild<QComboBox*>("distribution"),*picker=editor.findChild<QComboBox*>("zoneSources");
        check(mode->count()==4,"editor exposes Multisource as fourth mode");mode->setCurrentIndex(3);editor.findChild<QTabWidget*>("zoneTabs")->setCurrentIndex(3);pump();
        check(picker->isVisible()&&!editor.findChild<QDoubleSpinBox*>("uvW")->isEnabled(),"Multisource exposes input picker and disables Custom UV edits");
        for(int i=0;i<5;++i){editor.select(size_t(i));auto uuid=QString::fromUtf8(obs_source_get_uuid(inputs[size_t(i)]));picker->setCurrentIndex(picker->findData(uuid));pump();}
        auto working=editor.workingLayout();bool correct=true;for(int i=0;i<5;++i)correct=correct&&working.zones[size_t(i)].input_uuid==obs_source_get_uuid(inputs[size_t(i)]);check(correct,"five distinct sources assigned to five zones in one editor");
        auto *settings=obs_source_get_settings(source);check(mapping::read(settings).mode==mapping::Mode::Custom,"source assignments remain pending until Apply");obs_data_release(settings);
        editor.undoEdit();check(editor.workingLayout().zones[4].input_uuid.empty(),"undo restores inherited zone input");editor.redoEdit();check(editor.workingLayout().zones[4].input_uuid==obs_source_get_uuid(inputs[4]),"redo restores explicit zone input");
        mode->setCurrentIndex(1);pump();check(!picker->isVisible()&&editor.workingLayout().zones[4].input_uuid==obs_source_get_uuid(inputs[4]),"Repeat hides input control while retaining assignments");mode->setCurrentIndex(3);pump();check(editor.workingLayout().zones[4].uv.w==.3f,"mode roundtrip preserves Custom UV region");
        editor.zoneAction("duplicate");check(editor.workingLayout().zones.back().input_uuid==obs_source_get_uuid(inputs[4]),"duplicating zone preserves explicit input");editor.zoneAction("add");check(editor.workingLayout().zones.back().input_uuid.empty(),"new zone inherits main source");editor.undoEdit();editor.undoEdit();
        editor.applyEdit();check(editor.isVisible(),"Apply commits Multisource and keeps editor open");pump();settings=obs_source_get_settings(source);working=mapping::read(settings);check(working.mode==mapping::Mode::Multisource&&working.zones[4].input_uuid==obs_source_get_uuid(inputs[4]),"Apply persists per-zone bindings on original");obs_data_release(settings);
        QString error;const auto path=output+"/multisource-portable.mapper.json";check(editor.exportPreset(path,"Multisource QA",error),"Multisource portable preset exports");auto bytes=MapperPresets::readFile(path,error);bool privateIds=false;for(auto *input:inputs)privateIds=privateIds||bytes.contains(obs_source_get_uuid(input));check(!privateIds,"portable preset contains no nested source UUID");
        editor.select(2);picker->setCurrentIndex(0);pump();editor.reject();
    }
    {
        MapperEditor editor(source);editor.show();pump();check(editor.workingLayout().zones[2].input_uuid==obs_source_get_uuid(inputs[2]),"Cancel discards post-Apply binding change");
        editor.select(2);QString error;auto id=editor.importPreset(output+"/multisource-portable.mapper.json",error);check(!id.isEmpty()&&editor.workingLayout().zones[2].input_uuid==obs_source_get_uuid(inputs[2]),"applying portable preset preserves local matching zone bindings");
        editor.findChild<QTabWidget*>("zoneTabs")->setCurrentIndex(3);pump();auto screenshot=editor.grab();auto gpu=editor.preview->renderFrame();{QPainter painter(&screenshot);painter.drawImage(QRect(editor.preview->mapTo(&editor,QPoint()),editor.preview->size()),gpu);}check(screenshot.save(output+"/multisource-editor.png"),"Multisource editor GPU artifact saved");editor.reject();
    }
    obs_source_release(source);pump();for(auto *input:inputs)obs_source_release(input);
}
