import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import "../components"

Item {
    id: editor
    objectName: "profileEditor"
    property var backend: typeof profileManager !== "undefined" ? profileManager : null
    property string selectedProfileId: ""
    property string selectedRuleId: ""
    property string page: "profiles"
    readonly property bool ru: settings.language === "ru"
    readonly property var profiles: backend ? backend.profiles : []
    readonly property var rules: backend ? backend.rules : []
    readonly property var selectedProfile: profiles.find(p=>p.id===selectedProfileId)||({})
    readonly property var targetOptions: profiles.map(p=>({id:p.id,name:p.name}))
    readonly property string automationStatus: !backend ? (ru?"Профили недоступны":"Profiles unavailable")
        : !backend.automaticEnabled ? (ru?"Автоматизация выключена":"Automation off")
        : backend.manualOverride ? (ru?"Ручной выбор имеет приоритет":"Manual selection takes priority")
        : backend.automationPaused ? (ru?"Автоматизация на паузе":"Automation paused")
        : (ru?"Правила включены":"Rules enabled")
    function selectAvailable(){if(!profiles.some(p=>p.id===selectedProfileId))selectedProfileId=profiles.some(p=>p.id===String(backend?backend.activeProfileId:""))?backend.activeProfileId:profiles.length?profiles[0].id:""}
    function profileName(id){return (profiles.find(p=>p.id===id)||{}).name||"—"}
    function createNamed(name){if(!backend)return "";const id=backend.createProfile(name);if(id)selectedProfileId=id;return id}
    function duplicateSelected(){if(!backend||!selectedProfileId)return "";const id=backend.duplicateProfile(selectedProfileId,"");if(id)selectedProfileId=id;return id}
    function deleteSelected(){if(!backend||!selectedProfileId)return false;const result=backend.removeProfile(selectedProfileId);selectAvailable();return result}
    function importFrom(url){if(!backend)return "";const id=backend.importFile(url);if(id){selectedProfileId=id;page="profiles"}return id}
    function exportTo(url){return backend&&selectedProfileId?backend.exportFile(selectedProfileId,url):false}
    function ruleSummary(rule){
        const c=rule.conditions||{},parts=[]
        if(c.runningApp)parts.push((ru?"Запущено: ":"Running: ")+c.runningApp)
        if(c.foregroundApp)parts.push((ru?"Активно: ":"Foreground: ")+c.foregroundApp)
        if(c.fullscreen!==undefined)parts.push(c.fullscreen?(ru?"Полный экран":"Fullscreen"):(ru?"Оконный режим":"Windowed"))
        if(c.power)parts.push(c.power==="ac"?(ru?"Электросеть":"AC power"):(ru?"От батареи":"On battery"))
        if(c.batteryBelow!==undefined)parts.push((ru?"Заряд ниже ":"Battery below ")+c.batteryBelow+"%")
        if(c.timeStart)parts.push(c.timeStart+"–"+c.timeEnd)
        if(c.additionalMonitor!==undefined)parts.push(c.additionalMonitor?(ru?"Есть внешний монитор":"Additional monitor connected"):(ru?"Один монитор":"Single monitor"))
        return parts.join(" · ")
    }
    function editRule(rule){
        selectedRuleId=rule?rule.id:""
        const c=rule?rule.conditions||{}:({})
        ruleName.text=rule?rule.name:""
        ruleEnabled.checked=rule?rule.enabled:true
        rulePriority.text=String(rule?rule.priority:100)
        ruleTarget.currentIndex=Math.max(0,targetOptions.findIndex(p=>p.id===(rule?rule.profileId:selectedProfileId)))
        runningApp.text=c.runningApp||"";foregroundApp.text=c.foregroundApp||""
        fullscreen.currentIndex=c.fullscreen===undefined?0:c.fullscreen?1:2
        power.currentIndex=!c.power?0:c.power==="ac"?1:2
        additionalMonitor.currentIndex=c.additionalMonitor===undefined?0:c.additionalMonitor?1:2
        useBattery.checked=c.batteryBelow!==undefined;batteryThreshold.text=String(c.batteryBelow===undefined?20:c.batteryBelow)
        useTime.checked=!!c.timeStart;timeStart.text=c.timeStart||"09:00";timeEnd.text=c.timeEnd||"18:00"
        ruleDialog.open()
    }
    function saveRule(){
        if(!backend||!targetOptions[ruleTarget.currentIndex])return false
        const conditions={}
        if(runningApp.text.trim())conditions.runningApp=runningApp.text.trim()
        if(foregroundApp.text.trim())conditions.foregroundApp=foregroundApp.text.trim()
        if(fullscreen.currentIndex)conditions.fullscreen=fullscreen.currentIndex===1
        if(power.currentIndex)conditions.power=power.currentIndex===1?"ac":"battery"
        if(additionalMonitor.currentIndex)conditions.additionalMonitor=additionalMonitor.currentIndex===1
        if(useBattery.checked)conditions.batteryBelow=Number(batteryThreshold.text)
        if(useTime.checked){conditions.timeStart=timeStart.text;conditions.timeEnd=timeEnd.text}
        const rule={name:ruleName.text.trim()||(ru?"Правило":"Rule"),profileId:targetOptions[ruleTarget.currentIndex].id,enabled:ruleEnabled.checked,priority:Number(rulePriority.text),conditions:conditions}
        if(selectedRuleId)rule.id=selectedRuleId
        const id=backend.upsertRule(rule)
        if(id){selectedRuleId=id;ruleDialog.close();return true}return false
    }
    onProfilesChanged:selectAvailable()
    Component.onCompleted:selectAvailable()

    component Caption: Label {textFormat:Text.PlainText;color:theme.muted;font.pixelSize:11;Layout.fillWidth:true;wrapMode:Text.WordWrap}
    component TriState: FluxCombo {Layout.fillWidth:true;model:editor.ru?["Не учитывать","Да","Нет"]:["Ignore","Yes","No"]}
    ColumnLayout {
        anchors.fill:parent;spacing:12
        FluxGlassSurface {
            Layout.fillWidth:true;Layout.preferredHeight:statusColumn.implicitHeight+24
            radius:18;inset:0;tint:theme.surface;interactive:false;borderStrength:0.25
            ColumnLayout {
                id:statusColumn;anchors.fill:parent;anchors.margins:12;spacing:8
                RowLayout {Layout.fillWidth:true
                    Rectangle {width:5;height:5;radius:3;color:editor.backend&&editor.backend.automaticEnabled&&!editor.backend.manualOverride&&!editor.backend.automationPaused?theme.accent:theme.muted}
                    Label {objectName:"profileAutomationStatus";text:editor.automationStatus;textFormat:Text.PlainText;Layout.fillWidth:true;wrapMode:Text.WordWrap;color:theme.foreground;font.pixelSize:13}
                    FluxSwitch {objectName:"profileAutomaticSwitch";checked:editor.backend?editor.backend.automaticEnabled:false;enabled:!!editor.backend;Accessible.name:editor.ru?"Автоматическое переключение":"Automatic switching";onClicked:editor.backend.automaticEnabled=checked}
                }
                Flow {Layout.fillWidth:true;spacing:6
                    FluxCombo {id:pauseDuration;objectName:"profilePauseDuration";width:editor.width<500?138:164;model:editor.ru?["15 минут","30 минут","1 час","До возобновления"]:["15 minutes","30 minutes","1 hour","Until resumed"];currentIndex:1}
                    FluxButton {objectName:"profilePauseButton";text:editor.ru?"Пауза":"Pause";enabled:editor.backend&&editor.backend.automaticEnabled;onClicked:editor.backend.pauseAutomation([15,30,60,0][pauseDuration.currentIndex])}
                    FluxButton {objectName:"profileResumeButton";text:editor.ru?"Возобновить правила":"Resume rules";enabled:editor.backend&&(editor.backend.manualOverride||editor.backend.automationPaused);onClicked:editor.backend.resumeAutomatic()}
                }
                Caption {visible:editor.backend&&editor.backend.manualOverride;text:editor.ru?"Ручной выбор действует до нажатия «Возобновить правила».":"Manual selection stays in effect until you resume rules."}
                Caption {visible:editor.backend&&editor.backend.automationPaused;text:editor.backend&&editor.backend.pausedUntil>0?(editor.ru?"Пауза до ":"Paused until ")+Qt.formatDateTime(new Date(editor.backend.pausedUntil*1000),"hh:mm"):(editor.ru?"Пауза до ручного возобновления":"Paused until manually resumed")}
                Caption {visible:editor.backend&&!!editor.backend.pendingProfileId;text:(editor.ru?"Ожидает завершения редактирования: ":"Waiting for editing to finish: ")+editor.profileName(editor.backend?editor.backend.pendingProfileId:"")}
            }
        }
        Label {visible:editor.backend&&!!editor.backend.error;text:editor.backend?editor.backend.error:"";textFormat:Text.PlainText;Layout.fillWidth:true;wrapMode:Text.WordWrap;color:theme.warning;font.pixelSize:11}
        RowLayout {Layout.fillWidth:true
            FluxButton {text:editor.ru?"Профили":"Profiles";accent:editor.page==="profiles";onClicked:editor.page="profiles"}
            FluxButton {text:editor.ru?"Правила":"Rules";accent:editor.page==="rules";onClicked:editor.page="rules"}
            Item {Layout.fillWidth:true}
            Label {text:editor.page==="profiles"?editor.profiles.length:editor.rules.length;color:theme.muted;font.pixelSize:12}
        }
        ScrollView {
            id:pageScroll;Layout.fillWidth:true;Layout.fillHeight:true;clip:true;contentWidth:availableWidth
            ScrollBar.horizontal.policy:ScrollBar.AlwaysOff
            ColumnLayout {
                width:pageScroll.availableWidth;spacing:12
                ColumnLayout {visible:editor.page==="profiles";Layout.fillWidth:true;spacing:12
                    Flow {Layout.fillWidth:true;spacing:6
                        FluxButton {objectName:"profileCreateButton";text:editor.ru?"Создать из текущего":"Capture current layout";accent:true;enabled:!!editor.backend;onClicked:{newName.text="";newProfileDialog.open()}}
                        FluxButton {objectName:"profileImportButton";text:editor.ru?"Импорт":"Import";enabled:!!editor.backend;onClicked:importDialog.open()}
                        FluxButton {objectName:"profileExportButton";text:editor.ru?"Экспорт выбранного":"Export selected";enabled:!!editor.selectedProfileId;onClicked:exportDialog.open()}
                    }
                    Flow {
                        id:profileGrid;Layout.fillWidth:true;spacing:10
                        Repeater {model:editor.profiles
                            FluxButton {
                                id:profileCard;required property var modelData
                                objectName:"profileCard_"+modelData.id
                                width:profileGrid.width>=700?(profileGrid.width-10)/2:profileGrid.width
                                implicitHeight:78;accent:editor.selectedProfileId===modelData.id
                                text:String(modelData.name);onClicked:editor.selectedProfileId=modelData.id
                                contentItem:ColumnLayout {spacing:5
                                    Label {text:String(profileCard.modelData.name);textFormat:Text.PlainText;color:profileCard.accent?"#15251e":theme.foreground;font.pixelSize:15;font.weight:Font.DemiBold;Layout.fillWidth:true;elide:Text.ElideRight}
                                    Label {text:String(profileCard.modelData.widgetCount)+(editor.ru?" виджетов":" widgets")+(editor.backend&&editor.backend.activeProfileId===profileCard.modelData.id?(editor.ru?" · Активен":" · Active"):profileCard.modelData.builtin?(editor.ru?" · Стандартный":" · Built-in"):"");textFormat:Text.PlainText;color:profileCard.accent?"#294b3c":theme.muted;font.pixelSize:11;Layout.fillWidth:true;elide:Text.ElideRight}
                                }
                            }
                        }
                    }
                    FluxGlassSurface {
                        visible:!!editor.selectedProfileId;Layout.fillWidth:true;Layout.preferredHeight:selectedColumn.implicitHeight+28;radius:18;inset:0;tint:theme.surface;interactive:false;borderStrength:0.25
                        ColumnLayout {id:selectedColumn;anchors.fill:parent;anchors.margins:14;spacing:10
                            Caption {text:editor.ru?"ВЫБРАННЫЙ ПРОФИЛЬ":"SELECTED PROFILE"}
                            RowLayout {Layout.fillWidth:true
                                FluxField {id:selectedName;objectName:"profileRenameField";Layout.fillWidth:true;text:editor.selectedProfile.name||"";maximumLength:80;placeholderText:editor.ru?"Название профиля":"Profile name"}
                                FluxButton {objectName:"profileRenameButton";text:editor.ru?"Переименовать":"Rename";enabled:!!editor.selectedProfileId;onClicked:editor.backend.renameProfile(editor.selectedProfileId,selectedName.text)}
                            }
                            Flow {Layout.fillWidth:true;spacing:6
                                FluxButton {objectName:"profileApplyButton";text:editor.ru?"Применить вручную":"Apply manually";accent:true;onClicked:editor.backend.applyProfile(editor.selectedProfileId,true)}
                                FluxButton {objectName:"profileSaveButton";text:editor.ru?"Обновить из текущего":"Save current into profile";onClicked:editor.backend.saveCurrent(editor.selectedProfileId)}
                                FluxButton {objectName:"profileDuplicateButton";text:editor.ru?"Дублировать":"Duplicate";onClicked:editor.duplicateSelected()}
                                FluxButton {objectName:"profileDeleteButton";text:editor.ru?"Удалить":"Delete";enabled:editor.profiles.length>1;onClicked:editor.deleteSelected()}
                            }
                            Caption {visible:editor.backend&&editor.backend.activeProfileId===editor.selectedProfileId&&editor.backend.modified;text:editor.ru?"Текущая компоновка отличается от сохранённой. Обновите профиль, чтобы сохранить изменения.":"Your layout differs from the saved profile. Update the profile to keep these changes."}
                        }
                    }
                }
                ColumnLayout {visible:editor.page==="rules";Layout.fillWidth:true;spacing:12
                    Caption {text:editor.ru?"Условия внутри правила объединяются через И. Побеждает правило с наибольшим приоритетом; одинаковый приоритет сохраняет порядок списка.":"Conditions within a rule use AND. Higher priority wins; ties keep the list order."}
                    FluxButton {objectName:"profileAddRuleButton";text:editor.ru?"Добавить правило":"Add rule";accent:true;enabled:editor.profiles.length>0;onClicked:editor.editRule(null)}
                    Caption {text:editor.ru?"Когда ни одно правило не подошло":"When no rule matches"}
                    FluxCombo {objectName:"profileFallbackSelector";Layout.fillWidth:true;model:[{id:"",name:editor.ru?"Оставить текущую компоновку":"Keep current layout"}].concat(editor.targetOptions);textRole:"name";currentIndex:Math.max(0,model.findIndex(p=>p.id===(editor.backend?editor.backend.fallbackProfileId:"")));enabled:!!editor.backend;onActivated:editor.backend.fallbackProfileId=model[currentIndex].id}
                    Repeater {model:editor.rules
                        FluxGlassSurface {
                            id:ruleCard;required property var modelData;Layout.fillWidth:true;Layout.preferredHeight:ruleColumn.implicitHeight+24;radius:17;inset:0;tint:theme.surface;interactive:false;borderStrength:0.25
                            ColumnLayout {id:ruleColumn;anchors.fill:parent;anchors.margins:12;spacing:7
                                RowLayout {Layout.fillWidth:true
                                    Label {text:String(ruleCard.modelData.name);textFormat:Text.PlainText;color:theme.foreground;font.pixelSize:14;font.weight:Font.DemiBold;Layout.fillWidth:true;elide:Text.ElideRight}
                                    Label {text:String(ruleCard.modelData.priority);color:theme.accent;font.pixelSize:12}
                                }
                                Caption {text:editor.profileName(ruleCard.modelData.profileId)+" · "+editor.ruleSummary(ruleCard.modelData)}
                                Flow {Layout.fillWidth:true;spacing:6
                                    FluxSwitch {text:editor.ru?"Включено":"Enabled";checked:!!ruleCard.modelData.enabled;onClicked:editor.backend.upsertRule(Object.assign({},ruleCard.modelData,{enabled:checked}))}
                                    FluxButton {objectName:"profileEditRule_"+ruleCard.modelData.id;text:editor.ru?"Изменить":"Edit";onClicked:editor.editRule(ruleCard.modelData)}
                                    FluxButton {objectName:"profileDeleteRule_"+ruleCard.modelData.id;text:editor.ru?"Удалить":"Delete";onClicked:editor.backend.removeRule(ruleCard.modelData.id)}
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    FluxDialog {
        id:newProfileDialog;objectName:"profileNewDialog";parent:Overlay.overlay;anchors.centerIn:parent;modal:true;width:Math.min(430,editor.Window.window?editor.Window.window.width-40:editor.width)
        title:editor.ru?"Новый профиль":"New profile"
        contentItem:FluxField {id:newName;objectName:"profileNewName";maximumLength:80;placeholderText:editor.ru?"Название":"Name";onAccepted:if(editor.createNamed(text)){newProfileDialog.close()}}
        footer:RowLayout {spacing:8;FluxButton {text:editor.ru?"Отмена":"Cancel";onClicked:newProfileDialog.close()} FluxButton {objectName:"profileCreateConfirm";text:editor.ru?"Создать":"Create";accent:true;onClicked:if(editor.createNamed(newName.text))newProfileDialog.close()}}
    }
    FluxDialog {
        id:ruleDialog;objectName:"profileRuleDialog";parent:Overlay.overlay;anchors.centerIn:parent;modal:true
        width:Math.min(660,editor.Window.window?editor.Window.window.width-40:editor.width);height:Math.min(720,editor.Window.window?editor.Window.window.height-56:700)
        title:editor.selectedRuleId?(editor.ru?"Изменить правило":"Edit rule"):(editor.ru?"Новое правило":"New rule")
        contentItem:ScrollView {id:ruleScroll;clip:true;contentWidth:availableWidth
            ColumnLayout {width:ruleScroll.availableWidth;spacing:9
                FluxField {id:ruleName;objectName:"profileRuleName";Layout.fillWidth:true;maximumLength:80;placeholderText:editor.ru?"Название правила":"Rule name"}
                FluxSwitch {id:ruleEnabled;text:editor.ru?"Включено":"Enabled"}
                Caption {text:editor.ru?"Применить профиль":"Apply profile"}
                FluxCombo {id:ruleTarget;objectName:"profileRuleTarget";Layout.fillWidth:true;model:editor.targetOptions;textRole:"name"}
                Caption {text:editor.ru?"Приоритет · 0–1000":"Priority · 0–1000"}
                FluxField {id:rulePriority;objectName:"profileRulePriority";Layout.fillWidth:true;validator:IntValidator {bottom:0;top:1000} maximumLength:4;inputMethodHints:Qt.ImhDigitsOnly}
                Caption {text:editor.ru?"Приложение запущено · имя .exe или AUMID":"Application running · .exe name or AUMID"}
                FluxField {id:runningApp;objectName:"profileRuleRunningApp";Layout.fillWidth:true;maximumLength:512;placeholderText:"code.exe"}
                Caption {text:editor.ru?"Активное приложение · имя .exe или AUMID":"Foreground application · .exe name or AUMID"}
                FluxField {id:foregroundApp;objectName:"profileRuleForegroundApp";Layout.fillWidth:true;maximumLength:512;placeholderText:editor.ru?"Не учитывать":"Ignore"}
                Caption {text:editor.ru?"Полноэкранный режим":"Fullscreen"}
                TriState {id:fullscreen;objectName:"profileRuleFullscreen"}
                Caption {text:editor.ru?"Источник питания":"Power source"}
                FluxCombo {id:power;objectName:"profileRulePower";Layout.fillWidth:true;model:editor.ru?["Не учитывать","Электросеть","Батарея"]:["Ignore","AC power","Battery"]}
                FluxSwitch {id:useBattery;text:editor.ru?"Учитывать низкий заряд":"Match low battery"}
                FluxField {id:batteryThreshold;objectName:"profileRuleBattery";visible:useBattery.checked;Layout.fillWidth:true;validator:IntValidator {bottom:1;top:100} maximumLength:3;placeholderText:editor.ru?"Заряд ниже, %":"Battery below, %"}
                FluxSwitch {id:useTime;text:editor.ru?"Учитывать время суток":"Match time of day"}
                RowLayout {visible:useTime.checked;Layout.fillWidth:true
                    FluxField {id:timeStart;objectName:"profileRuleTimeStart";Layout.fillWidth:true;maximumLength:5;placeholderText:"HH:mm"}
                    Label {text:"–";color:theme.muted}
                    FluxField {id:timeEnd;objectName:"profileRuleTimeEnd";Layout.fillWidth:true;maximumLength:5;placeholderText:"HH:mm"}
                }
                Caption {visible:useTime.checked;text:editor.ru?"Интервал может переходить через полночь. Оба времени обязательны.":"The interval may cross midnight. Both times are required."}
                Caption {text:editor.ru?"Подключён дополнительный монитор":"Additional monitor connected"}
                TriState {id:additionalMonitor;objectName:"profileRuleAdditionalMonitor"}
                Caption {text:editor.ru?"Пустые поля не участвуют. Все выбранные условия должны совпасть.":"Empty fields are ignored. All selected conditions must match."}
                Label {visible:editor.backend&&!!editor.backend.error;text:editor.backend?editor.backend.error:"";textFormat:Text.PlainText;color:theme.warning;Layout.fillWidth:true;wrapMode:Text.WordWrap}
            }
        }
        footer:RowLayout {spacing:8;FluxButton {text:editor.ru?"Отмена":"Cancel";onClicked:ruleDialog.close()} FluxButton {objectName:"profileSaveRuleButton";text:editor.ru?"Сохранить":"Save";accent:true;onClicked:editor.saveRule()}}
    }
    FileDialog {id:importDialog;objectName:"profileImportDialog";title:editor.ru?"Импорт профиля FluxBar":"Import FluxBar profile";fileMode:FileDialog.OpenFile;nameFilters:["FluxBar profile (*.json)"];onAccepted:editor.importFrom(selectedFile)}
    FileDialog {id:exportDialog;objectName:"profileExportDialog";title:editor.ru?"Экспорт профиля FluxBar":"Export FluxBar profile";fileMode:FileDialog.SaveFile;defaultSuffix:"json";nameFilters:["FluxBar profile (*.json)"];onAccepted:editor.exportTo(selectedFile)}
}
