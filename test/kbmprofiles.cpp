// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
#include "kbmprofiles.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <cstdio>
int main(int argc,char **argv) {
    QCoreApplication app(argc,argv); QTemporaryDir dir; kbm::Config a,b;
    a.sensitivityX=2.3;a.sensitivityY=.7;a.exponent=1.8;a.invertY=true;a.rollingWindow=true;
    a.deadzone=.15;a.antiDeadzone=.21;a.maximum=.8;a.smoothingMs=24;a.recenterMs=90;a.walkTilt=.3;
    const int num8=KbmProfiles::bindingKey(Qt::Key_8,Qt::KeypadModifier);
    QMap<int,int> keys{{kbm::Cross,Qt::Key_X},{kbm::PS,Qt::Key_P},{kbm::RightStickUp,num8}},mouse{{kbm::L2,2},{kbm::R2,1}};
    { QSettings s(dir.filePath("controls.ini"),QSettings::IniFormat);s.beginGroup("profiles/A");KbmProfiles::save(s,a,keys,mouse);s.sync(); }
    QMap<int,int> loadedKeys,loadedMouse;
    { QSettings s(dir.filePath("controls.ini"),QSettings::IniFormat);s.beginGroup("profiles/A");KbmProfiles::load(s,b,loadedKeys,loadedMouse); }
    if(b.sensitivityX!=2.3 || b.sensitivityY!=.7 || b.exponent!=1.8 || !b.invertY || !b.rollingWindow || b.deadzone!=.15
        || b.antiDeadzone!=.21 || b.maximum!=.8 || b.smoothingMs!=24 || b.recenterMs!=90 || b.walkTilt!=.3
        || loadedKeys[kbm::Cross]!=Qt::Key_X || loadedMouse[kbm::R2]!=1 || loadedMouse[kbm::L2]!=2) return 1;
    QSettings s(dir.filePath("controls.ini"),QSettings::IniFormat);s.beginGroup("profiles/B");
    s.setValue("sensitivityX",-10);s.setValue("maximum",8);s.setValue("key0",int(Qt::Key_Escape));s.setValue("mouse0",999);
    KbmProfiles::load(s,b,loadedKeys,loadedMouse);
    if(b.sensitivityX!=.01 || b.maximum!=1 || loadedKeys[0]!=0 || loadedMouse[0]!=5) return 2;
    s.endGroup();s.beginGroup("profiles/A"); KbmProfiles::load(s,b,loadedKeys,loadedMouse);
    if(b.sensitivityX!=2.3 || loadedKeys[kbm::Cross]!=Qt::Key_X) return 3;
    if(loadedKeys[kbm::RightStickUp]!=num8 || num8==Qt::Key_8
        || KbmProfiles::bindingKey(Qt::Key_Up,Qt::KeypadModifier)!=num8) return 4;
    s.endGroup();s.beginGroup("profiles/Legacy");
    s.setValue("key0",int(Qt::Key_Z));
    QMap<int,int> legacyKeys{{kbm::RightStickUp,num8}},legacyMouse;
    KbmProfiles::load(s,b,legacyKeys,legacyMouse);
    if(legacyKeys[kbm::Cross]!=Qt::Key_Z || legacyKeys[kbm::RightStickUp]!=num8) return 5;
    s.endGroup();
    if (KbmProfiles::loadMicrophoneHotkey(s) != Qt::Key_Apostrophe) return 6;
    const int micKey = KbmProfiles::shortcutKey(Qt::Key_M, Qt::ControlModifier);
    if (!KbmProfiles::canAssignMicrophoneHotkey(micKey)
        || KbmProfiles::shortcutKey(Qt::Key_M, Qt::NoModifier) == micKey
        || KbmProfiles::canAssignMicrophoneHotkey(KbmProfiles::shortcutKey(Qt::Key_O, Qt::ControlModifier))
        || KbmProfiles::canAssignMicrophoneHotkey(Qt::Key_F11)
        || KbmProfiles::canAssignMicrophoneHotkey(Qt::Key_Escape)) return 7;
    s.setValue(KbmProfiles::microphoneHotkeySetting, micKey);
    s.sync();
    QSettings reopened(s.fileName(), QSettings::IniFormat);
    if (KbmProfiles::loadMicrophoneHotkey(reopened) != micKey) return 8;
    reopened.setValue(KbmProfiles::microphoneHotkeySetting, int(Qt::Key_F1));
    if (KbmProfiles::loadMicrophoneHotkey(reopened) != Qt::Key_Apostrophe) return 9;
    s.beginGroup("profiles/LegacyTriggers");
    // Older profiles may override a default key or have saved the former 50% key.
    s.setValue("key0", int(Qt::Key_2));
    s.setValue("key31", int(Qt::Key_F7));
    kbm::Config triggerConfig;
    QMap<int, int> triggerKeys{{kbm::L2Pressure, Qt::Key_2}, {kbm::R2Pressure, Qt::Key_5}};
    QMap<int, int> triggerMouse{{kbm::R2, 1}, {kbm::L2, 2}};
    KbmProfiles::load(s, triggerConfig, triggerKeys, triggerMouse);
    if (triggerKeys[kbm::Cross] != Qt::Key_2 || triggerKeys[kbm::L2Pressure] != 0
        || triggerKeys[kbm::R2Pressure] != Qt::Key_F7 || triggerConfig.l2Pressure != 50
        || triggerConfig.r2Pressure != 50 || triggerMouse[kbm::L2] != 2 || triggerMouse[kbm::R2] != 1) return 10;

    triggerKeys[kbm::L2Pressure] = Qt::Key_F6;
    triggerKeys[kbm::R2Pressure] = 0;
    triggerConfig.l2Pressure = 37;
    triggerConfig.r2Pressure = 83;
    KbmProfiles::save(s, triggerConfig, triggerKeys, triggerMouse);
    triggerKeys.clear();
    triggerConfig = {};
    KbmProfiles::load(s, triggerConfig, triggerKeys, triggerMouse);
    if (triggerKeys[kbm::L2Pressure] != Qt::Key_F6 || triggerKeys[kbm::R2Pressure] != 0
        || triggerConfig.l2Pressure != 37 || triggerConfig.r2Pressure != 83 || s.value("key31").toInt() != Qt::Key_F7) return 11;
    std::puts("PASS: input profiles, microphone shortcut persistence, and reserved keys");
}
