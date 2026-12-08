// SPDX-License-Identifier: GPL-2.0-or-later
#include "../src/visible-region.hpp"
static void test_editor_fixes(obs_source_t *input,const QString &output){
    auto *settings=obs_data_create();obs_data_set_string(settings,"input_uuid",obs_source_get_uuid(input));auto *source=obs_source_create_private("obs_screen_mapper","Editor fixes QA",settings);obs_data_release(settings);
    {
        MapperEditor editor(source);editor.show();pump();editor.findChild<QDoubleSpinBox*>("dstW")->setValue(80);editor.findChild<QDoubleSpinBox*>("dstX")->setValue(10);auto before=editor.workingLayout().zones[0].destination;
        click(editor,"addZone");auto zones=editor.workingLayout().zones;check(zones.size()==2&&zones[0].destination.x==before.x&&zones[0].destination.w==before.w&&zones[1].destination.w==1,"Add preserves prior placement and gives new zone full dimensions");editor.undoEdit();
        editor.findChild<QDoubleSpinBox*>("dstW")->setValue(100);editor.findChild<QDoubleSpinBox*>("dstX")->setValue(0);
        editor.findChild<QTabWidget*>("zoneTabs")->setCurrentIndex(2);editor.findChild<QComboBox*>("maskType")->setCurrentIndex(2);editor.findChild<QDoubleSpinBox*>("mask_width")->setValue(60);editor.findChild<QDoubleSpinBox*>("mask_height")->setValue(40);editor.findChild<QCheckBox*>("showZones")->setChecked(false);pump();auto frame=editor.preview->renderFrame();click(editor,"fitMeshToMask");auto mesh=editor.workingLayout().zones[0].mesh;
        check(!mesh.smooth&&mesh.domain==2,"adapted rectangular mask defaults to linear mesh interpolation");check(frame==editor.preview->renderFrame(),"adapting a linear mesh does not alter cropped video pixels");editor.findChild<QCheckBox*>("showZones")->setChecked(true);pump();
        auto *curve=editor.findChild<QCheckBox*>("pointCurve");curve->setChecked(true);editor.findChild<QDoubleSpinBox*>("curveOutLength")->setValue(8);editor.findChild<QDoubleSpinBox*>("curveOutAngle")->setValue(20);pump();mesh=editor.workingLayout().zones[0].mesh;
        check(!mesh.curves.empty()&&mesh.curves[0].enabled[0]&&mesh.curves[0].outgoing[0].y>0,"selected mesh point exposes outgoing amplitude and angle controls");
        check(!editor.findChild<QDoubleSpinBox*>("curveInLength")->isEnabled()&&editor.findChild<QDoubleSpinBox*>("curveOutLength")->isEnabled(),"unused endpoint tangent controls are disabled rather than silently doing nothing");
        editor.findChild<QCheckBox*>("showZones")->setChecked(false);pump();auto curvedFrame=editor.preview->renderFrame();curve->setChecked(false);pump();auto linearFrame=editor.preview->renderFrame();check(curvedFrame!=linearFrame,"editor video pixels deform when a connected tangent changes");curve->setChecked(true);editor.findChild<QDoubleSpinBox*>("curveOutLength")->setValue(8);editor.findChild<QDoubleSpinBox*>("curveOutAngle")->setValue(20);editor.findChild<QCheckBox*>("showZones")->setChecked(true);pump();mesh=editor.workingLayout().zones[0].mesh;
        auto p=mapping::control_position(mesh,0);auto h=mesh.curves[0].outgoing[0];auto start=editor.preview->widgetPoint({p.x+h.x,p.y+h.y});drag(editor.preview,start,start+QPointF(10,-6));auto changed=editor.workingLayout().zones[0].mesh;
        check(changed.curves[0].outgoing[0].x!=h.x||changed.curves[0].outgoing[0].y!=h.y,"mouse dragging moves selected mesh tangent handle");
        editor.undoEdit();check(std::abs(editor.workingLayout().zones[0].mesh.curves[0].outgoing[0].y-h.y)<1e-5,"tangent drag is a single undo operation");editor.redoEdit();pump();
        auto image=editor.grab();auto gpu=editor.preview->renderFrame();{QPainter painter(&image);painter.drawImage(QRect(editor.preview->mapTo(&editor,QPoint()),editor.preview->size()),gpu);}check(image.save(output+"/mesh-curve-handles.png"),"mesh tangent editor artifact saved");
        editor.findChild<QComboBox*>("outputAntialiasing")->setCurrentIndex(1);editor.applyEdit();pump();
        settings=obs_source_get_settings(source);auto saved=mapping::read(settings);check(saved.antialiasing==2&&saved.zones[0].mesh.curves[0].enabled[0],"Apply persists antialiasing and manual mesh curve handles");obs_data_release(settings);
        QString error;const auto file=output+"/mesh-curve-handles.mapper.json";check(editor.exportPreset(file,"Mesh point curves",error),"schema 9 preset exports point curve handles and antialiasing");
        MapperPresets store(output+"/mesh-curve-cache");QJsonObject restored;QString name;check(store.materialize(MapperPresets::readFile(file,error),restored,name,error),"schema 9 preset with curve handles materializes");auto *copy=obs_data_create_from_json(QJsonDocument(restored).toJson().constData());auto roundtrip=mapping::read(copy);check(roundtrip.antialiasing==2&&roundtrip.zones[0].mesh.curves[0].enabled[0],"portable preset retains selected curve parameters");obs_data_release(copy);
        click(editor,"tool4");pump();auto zone=editor.workingLayout().zones[0];auto control=mapping::perspective_control(zone,0);auto q=mapping::project(zone.transform,0,0,1,1,control.x,control.y,1920,1080);start=editor.preview->widgetPoint({q.x,q.y});drag(editor.preview,start,start+QPointF(10,6));check(editor.workingLayout().zones[0].transform.corners[0].x!=zone.transform.corners[0].x,"perspective drag starts on the cropped mask control rather than full source");
        editor.reject();
    }
    obs_source_release(source);pump();
}
