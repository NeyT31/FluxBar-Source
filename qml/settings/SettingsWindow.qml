import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"
import "../popups"
import "../components/Format.js" as Format
import "../components/WidgetValues.js" as Values
ApplicationWindow {
    id: win
    objectName:"settingsWindow"
    width:Math.min(1040,panelController.availableWidth-16); height: Math.min(740,panelController.availableHeight); minimumWidth:Math.min(780,panelController.availableWidth-16);minimumHeight:Math.min(600,panelController.availableHeight)
    visible:false;title:ru?"FluxBar · Настройки":"FluxBar · Settings";transientParent:null;color:theme.canvas
    property bool ru: settings.language === "ru"
    property int section:0
    property string selectedInstanceId:""
    property string query:""
    property var navigationItems:[{id:0,icon:"grid",name:ru?"Основные":"General",keys:"язык экран language display"},{id:1,icon:"settings",name:ru?"Оформление":"Appearance",keys:"glass accent blur theme профиль тема акцент прозрачность блики"},{id:7,icon:"play",name:ru?"Анимации":"Motion",keys:"spring speed zoom пружина скорость иконки"},{id:2,icon:"cpu",name:ru?"Виджеты":"Widgets",keys:"cpu ram gpu battery network codex happ"},{id:3,icon:"music",name:"Dynamic Island",keys:"часы музыка календарь clock calendar music"},{id:4,icon:"codex",name:ru?"Интеграции":"Integrations",keys:"codex happ vpn"},{id:5,icon:"start",name:ru?"Панель задач":"Taskbar",keys:"windows appbar watchdog пуск восстановление"},{id:8,icon:"battery",name:ru?"Производительность":"Performance",keys:"quality power battery энергосбережение качество"},{id:9,icon:"pin",name:ru?"Конфиденциальность":"Privacy",keys:"privacy local данные локально"},{id:6,icon:"grid",name:ru?"О программе":"About",keys:"version версия"}]
    property var filteredNavigation:navigationItems.filter(p=>(p.name+" "+p.keys).toLowerCase().includes(query.toLowerCase()))
    property real pageOffset:0
    onSectionChanged:{pageOffset=8;pageEnter.restart()}
    NumberAnimation {id:pageEnter;target:win;property:"pageOffset";to:0;duration:theme.motionDuration("WindowTransition");easing.type:Easing.OutCubic}
    property var widgetList:widgetManager.widgets
    signal detailsRequested(string kind)
    signal instanceDetailsRequested(string kind,string instanceId)
    signal studioRequested()
    function enabled(id) {return widgetList.some(w=>w.id===id && w.enabled)}
    onVisibleChanged:if(visible) panelController.styleWindow(win)
    onClosing:event=>{event.accepted=false;hide()}
    palette.windowText:theme.foreground;palette.text:theme.foreground;palette.base:"#252831";palette.buttonText:theme.foreground;palette.highlight:theme.accent;palette.highlightedText:"#17251e"
    RowLayout {
        anchors.fill:parent;anchors.margins:12;spacing:10
        FluxGlassSurface {
            Layout.preferredWidth:win.width<800?160:240;Layout.fillHeight:true;tint:theme.surface;radius:24
            ScrollView {id:navigation;anchors.fill:parent;anchors.margins:14;clip:true
                ColumnLayout {width:Math.max(100,navigation.width-10);spacing:8
                    RowLayout {spacing:8
                        Image {source:"qrc:/qt/qml/FluxBar/assets/fluxbar.svg";Layout.preferredWidth:28;Layout.preferredHeight:28;sourceSize.width:28;sourceSize.height:28}
                        Label {text:"FluxBar";color:theme.foreground;font.pixelSize:win.width<800?20:24;font.weight:Font.DemiBold}
                    }
                    Label {text:win.ru?"Ваш Windows. Ваш ритм.":"Your Windows. Your rhythm.";color:theme.muted;font.pixelSize:theme.tokens.caption;wrapMode:Text.WordWrap;Layout.fillWidth:true}
                    FluxButton {text:"FluxBar Studio";accent:true;Layout.fillWidth:true;onClicked:win.studioRequested()}
                    Item {Layout.preferredHeight:14}
                    FluxField {Layout.fillWidth:true;placeholderText:win.ru?"Поиск настроек":"Find settings";onTextChanged:{win.query=text;if(win.filteredNavigation.length)win.section=win.filteredNavigation[0].id}}
                    Repeater {model:win.filteredNavigation
                        FluxButton {required property var modelData;text:modelData.name;Layout.fillWidth:true;implicitHeight:Math.max(38,contentItem.implicitHeight+12);accent:win.section===modelData.id;onClicked:win.section=modelData.id
                            contentItem:RowLayout {spacing:10;Item {Layout.preferredWidth:17;Layout.preferredHeight:17;Rectangle {anchors.fill:parent;radius:4;visible:win.section===modelData.id;color:"#223c31"} Image {anchors.centerIn:parent;source:"qrc:/qt/qml/FluxBar/assets/icons/"+(modelData.id===5?"grid":modelData.icon)+".svg";width:win.section===modelData.id?13:17;height:width}} Label {text:modelData.name;color:win.section===modelData.id?"#14251e":theme.foreground;Layout.fillWidth:true;font.pixelSize:12;wrapMode:Text.Wrap}}
                        }
                    }
                    Item {Layout.preferredHeight:14}
                    Label {text:"v0.0.7";color:theme.muted;font.pixelSize:theme.tokens.caption}
                    FluxButton {text:win.ru?"Выйти из FluxBar":"Quit FluxBar";Layout.fillWidth:true;onClicked:Qt.quit()}
                }
            }
        }
        ScrollView {
            id:scroll;Layout.fillWidth:true;Layout.fillHeight:true;clip:true;background:FluxGlassSurface {radius:24;tint:theme.surface}
            ColumnLayout {
                width:Math.max(240,win.width-(win.width<800?160:240)-88);x:28;y:26+win.pageOffset;spacing:18
                Label {text:(win.navigationItems.find(p=>p.id===win.section)||{}).name||"FluxBar";font.pixelSize:theme.tokens.pageTitle;font.weight:Font.DemiBold;color:theme.foreground}
                Label {text:win.ru?"Компактно снаружи. Больше возможностей внутри.":"Compact outside. More within.";color:theme.muted;font.pixelSize:12;Layout.fillWidth:true;wrapMode:Text.WordWrap}
                ColumnLayout {visible:win.section===10;Layout.fillWidth:true;spacing:14
                    Label {text:win.ru?"Параметры экземпляра":"Instance settings";color:theme.foreground;font.pixelSize:21;font.weight:Font.DemiBold}
                    Loader {active:win.section===10;Layout.fillWidth:true;sourceComponent:Component {WidgetInspector {instanceId:win.selectedInstanceId;onSelected:key=>win.selectedInstanceId=key}}}
                }
                RowLayout {visible:win.section===2;Layout.fillWidth:true
                    FluxSwitch {text:win.ru?"Редактировать на панели":"Edit on the panel";checked:widgetManager.engine.editMode;onClicked:widgetManager.engine.editMode=checked;Layout.fillWidth:true}
                    FluxButton {text:win.ru?"Добавить виджет":"Add widget";onClicked:catalog.openFor("bottom.left")}
                }
                ColumnLayout {visible:win.section===0;Layout.fillWidth:true;spacing:14
                    Label {text:win.ru?"Язык интерфейса":"Interface language";color:theme.foreground}
                    FluxCombo {model:["Русский","English"];currentIndex:win.ru?0:1;onActivated:settings.language=currentIndex===0?"ru":"en";Layout.fillWidth:true}
                    Label {text:win.ru?"Экран":"Display";color:theme.foreground}
                    FluxCombo {model:panelController.monitors;currentIndex:Math.min(settings.monitor,count-1);onActivated:settings.monitor=currentIndex;Layout.fillWidth:true}
                    Label {text:win.ru?"Настройки сохраняются автоматически. При нехватке места включаются компактный режим и меню переполнения.":"Settings save automatically. Compact mode and overflow menus keep every item accessible.";color:theme.muted;Layout.fillWidth:true;wrapMode:Text.WordWrap}
                    FluxButton {text:win.ru?"Восстановить настройки…":"Restore defaults…";onClicked:resetDialog.open()}
                }
                ColumnLayout {visible:win.section===1;Layout.fillWidth:true;spacing:12
                    ThemePreview {Layout.fillWidth:true}
                    Label {text:win.ru?"Компоновка нижней панели":"Bottom panel layout";color:theme.foreground}
                    FluxCombo {objectName:"panelModeSelector";Layout.fillWidth:true;model:["Floating Islands","Unified Glass","Seamless"];currentIndex:settings.visual.panelMode;onActivated:settings.setVisual("panelMode",currentIndex)}
                    Label {text:win.ru?"Материал нижней панели":"Bottom panel material";color:theme.foreground}
                    FluxCombo {Layout.fillWidth:true;model:win.ru?["Автоматически","Desktop Glass","Adaptive Glass","Obsidian"]:["Automatic","Desktop Glass","Adaptive Glass","Obsidian"];currentIndex:settings.visual.panelMaterial;onActivated:settings.setVisual("panelMaterial",currentIndex)}
                    Repeater {model:[{key:"panelOpacity",ru:"Непрозрачность общей подложки",en:"Shared surface opacity",min:0.65,max:1},{key:"desktopOpacity",ru:"Непрозрачность на рабочем столе",en:"Desktop opacity",min:0.4,max:1},{key:"appOpacity",ru:"Непрозрачность поверх приложений",en:"Application opacity",min:0.85,max:1},{key:"groupStrength",ru:"Выделение внутренних групп",en:"Inner group emphasis",min:0,max:0.5},{key:"padding",ru:"Внутренний отступ",en:"Inner padding",min:2,max:8}]
                        ColumnLayout {required property var modelData;Layout.fillWidth:true
                            Label {text:(win.ru?modelData.ru:modelData.en)+" · "+Number(settings.visual[modelData.key]).toFixed(2);color:theme.muted}
                            FluxSlider {Layout.fillWidth:true;from:modelData.min;to:modelData.max;stepSize:modelData.key==="padding"?1:0.01;value:settings.visual[modelData.key];onMoved:settings.setVisual(modelData.key,value)}
                        }
                    }
                    Label {text:win.ru?"Профили оформления":"Appearance profiles";color:theme.foreground;font.pixelSize:17}
                    Flow {Layout.fillWidth:true;spacing:6
                        Repeater {model:["Liquid Motion","Pure Glass","Obsidian","Minimal","Performance"];FluxButton {required property string modelData;text:modelData;accent:settings.visual.profile===modelData;onClicked:settings.applyProfile(modelData)}}
                    }
                    Label {text:win.ru?"Фирменный акцент · HEX":"Accent · HEX";color:theme.muted}
                    FluxField {Layout.fillWidth:true;text:settings.visual.accent;validator:RegularExpressionValidator {regularExpression:/#[0-9a-fA-F]{6}/} onEditingFinished:if(acceptableInput)settings.setVisual("accent",text)}
                    Repeater {model:[{key:"highlight",ru:"Блики",en:"Highlights"},{key:"shadow",ru:"Глубина теней",en:"Shadow depth"}]
                        ColumnLayout {required property var modelData;Layout.fillWidth:true
                            Label {text:win.ru?modelData.ru:modelData.en;color:theme.muted}
                            FluxSlider {from:0;to:1;value:settings.visual[modelData.key];onMoved:settings.setVisual(modelData.key,value);Layout.fillWidth:true}
                        }
                    }
                    FluxSwitch {text:win.ru?"Повышенный контраст поверхности":"Higher surface contrast";checked:settings.visual.contrast===1;onClicked:settings.setVisual("contrast",checked?1:0);Layout.fillWidth:true}
                    Label {text:win.ru?"Используется облегчённый многослойный материал. Настоящее backdrop-размытие не заявлено; захвата экрана нет.":"Layered lightweight material is used. True backdrop blur is not claimed; no screen capture.";wrapMode:Text.WordWrap;color:theme.muted;Layout.fillWidth:true}
                    FluxSlider {enabled:false;value:0;Layout.fillWidth:true;Accessible.name:win.ru?"Размытие недоступно":"Blur unavailable"}
                    Label {text:win.ru?"Тема":"Theme";color:theme.foreground}
                    RowLayout {Layout.fillWidth:true
                        Repeater {model:[{key:"glass",name:"Liquid Glass"},{key:"minimal",name:"Minimal"},{key:"fluent",name:"Fluent"}]
                            FluxButton {required property var modelData;text:modelData.name;accent:settings.theme===modelData.key;Layout.fillWidth:true;onClicked:settings.theme=modelData.key}
                        }
                    }
                    Label {text:(win.ru?"Высота панели · ":"Bar height · ")+settings.panelHeight+" px";color:theme.foreground}
                    FluxSlider {from:44;to:80;stepSize:2;value:settings.panelHeight;onMoved:settings.panelHeight=Math.round(value);Layout.fillWidth:true}
                    Label {text:(win.ru?"Нижний отступ · ":"Bottom margin · ")+settings.bottomMargin+" px";color:theme.foreground}
                    FluxSlider {from:0;to:40;stepSize:1;value:settings.bottomMargin;onMoved:settings.bottomMargin=Math.round(value);Layout.fillWidth:true}
                    Label {text:(win.ru?"Размер иконок · ":"Icon size · ")+settings.iconSize+" px";color:theme.foreground}
                    FluxSlider {from:18;to:32;stepSize:2;value:settings.iconSize;onMoved:settings.iconSize=Math.round(value);Layout.fillWidth:true}
                    Label {text:win.ru?"Интервал между приложениями":"App spacing";color:theme.muted}
                    FluxSlider {from:0;to:6;stepSize:1;value:settings.visual.spacing;onMoved:settings.setVisual("spacing",Math.round(value));Layout.fillWidth:true}
                    Label {text:(win.ru?"Непрозрачность · ":"Opacity · ")+Math.round(settings.opacity*100)+"%";color:theme.foreground}
                    FluxSlider {from:0.35;to:1;stepSize:0.05;value:settings.opacity;onMoved:settings.opacity=value;Layout.fillWidth:true}
                    Label {text:(win.ru?"Скругление · ":"Corner radius · ")+settings.radius+" px";color:theme.foreground}
                    FluxSlider {from:0;to:30;stepSize:1;value:settings.radius;onMoved:settings.radius=Math.round(value);Layout.fillWidth:true}
                    Label {text:win.ru?"Unified Glass и Seamless заполняют всю нижнюю область. Floating Islands сохраняет прозрачные промежутки, пропускающие клики.":"Unified Glass and Seamless fill the bottom area. Floating Islands keeps transparent click-through gaps.";color:theme.muted;Layout.fillWidth:true;wrapMode:Text.WordWrap}
                }
                GridLayout {visible:win.section===2;Layout.fillWidth:true;columns:win.width>=980?2:1;columnSpacing:12;rowSpacing:12
                    Repeater {model:win.widgetList
                        FluxGlassSurface {required property var modelData;Layout.fillWidth:true;implicitHeight:220;radius:20;tint:theme.raised
                            ColumnLayout {anchors.fill:parent;anchors.margins:12;spacing:4
                                RowLayout {Image {source:"qrc:/qt/qml/FluxBar/assets/icons/"+(modelData.icon||"grid")+".svg";Layout.preferredWidth:19;Layout.preferredHeight:19} Label {text:modelData.name;color:theme.foreground;font.pixelSize:14;font.weight:Font.DemiBold;Layout.fillWidth:true}
                                    FluxSwitch {enabled:modelData.id!=="launcher";checked:modelData.enabled;onClicked:widgetManager.setEnabled(modelData.instanceId,checked);Accessible.name:modelData.name;Layout.preferredWidth:48}
                                }
                                Label {text:modelData.id==="launcher"?(win.ru?"Оригинальное меню Windows":"Original Windows menu"):Values.primary(modelData.id,false,win.ru);color:theme.accent;font.pixelSize:16;font.weight:Font.DemiBold;Layout.fillWidth:true;elide:Text.ElideRight}
                                RowLayout {Layout.fillWidth:true
                                    FluxButton {text:win.ru?"Открыть":"Open";enabled:modelData.id!=="launcher";onClicked:win.instanceDetailsRequested(modelData.id,modelData.instanceId);Layout.fillWidth:true}
                                    FluxButton {text:win.ru?"Настроить":"Customize";onClicked:{win.selectedInstanceId=modelData.instanceId;win.section=10} Layout.fillWidth:true}
                                }
                                RowLayout {FluxCombo {enabled:modelData.id!=="launcher";model:modelData.id==="launcher"?[win.ru?"Центр":"Center"]:(win.ru?["Слева","Справа"]:["Left","Right"]);currentIndex:modelData.region==="right"?1:0;onActivated:widgetManager.setRegion(modelData.instanceId,["left","right"][currentIndex]);Layout.preferredWidth:160}
                                    IconButton {glyph:"up";onClicked:widgetManager.move(modelData.instanceId,-1);Accessible.name:win.ru?"Выше":"Move up"}
                                    IconButton {glyph:"down";onClicked:widgetManager.move(modelData.instanceId,1);Accessible.name:win.ru?"Ниже":"Move down"}
                                    Item {Layout.fillWidth:true}
                                }
                                RowLayout {Layout.fillWidth:true
                                    FluxSlider {id:sizeSlider;enabled:modelData.id!=="launcher";from:38;to:200;stepSize:2;value:modelData.width;onPressedChanged:if(!pressed) widgetManager.setSize(modelData.instanceId,Math.round(value));Layout.fillWidth:true}
                                    Label {text:Math.round(sizeSlider.value)+" px";color:theme.muted;Layout.preferredWidth:46}
                                }
                            }
                        }
                    }
                    Label {Layout.columnSpan:win.width>=980?2:1;text:win.ru?"Сбор прекращается, когда не остаётся включённых представлений. Для часов и музыки учитываются и островок, и нижняя панель.":"Collection stops when no enabled view needs it. Clock and music share their sources between the island and the bar.";color:theme.muted;Layout.fillWidth:true;wrapMode:Text.WordWrap}
                }
                ColumnLayout {visible:win.section===3;Layout.fillWidth:true;spacing:14
                    Label {text:"Flux Island 4.0 · Smart Ambient";font.pixelSize:20;font.weight:Font.DemiBold;color:theme.foreground}
                    FluxSwitch {text:win.ru?"Включить Dynamic Island":"Enable Dynamic Island";checked:settings.islandEnabled;onClicked:settings.islandEnabled=checked;Layout.fillWidth:true}
                    Label {text:settings.weatherPlace.name?(win.ru?"Город: ":"City: ")+settings.weatherPlace.name:(win.ru?"Выберите город для погоды":"Choose a city for weather");color:theme.accent;Layout.fillWidth:true;wrapMode:Text.WordWrap}
                    Label {visible:!settings.weatherPlace.name;text:win.ru?"Поиск передаёт введённый город Open-Meteo. Автоматической геолокации нет. Можно настроить позже.":"Search sends the entered city to Open-Meteo. No automatic geolocation. You can set this up later.";color:theme.muted;Layout.fillWidth:true;wrapMode:Text.WordWrap}
                    RowLayout {Layout.fillWidth:true
                        FluxField {id:weatherCity;objectName:"weatherCityField";Layout.fillWidth:true;placeholderText:win.ru?"Название города":"City name";enabled:settings.islandEnabled&&settings.islandWidgets.weather}
                        FluxButton {objectName:"weatherSearchButton";text:win.ru?"Найти":"Search";enabled:typeof ambientService!=="undefined"&&settings.islandEnabled&&settings.islandWidgets.weather&&weatherCity.text.trim().length>=2;onClicked:ambientService.searchLocations(weatherCity.text,settings.language)}
                    }
                    Label {visible:typeof ambientService!=="undefined"&&["loading","empty","offline"].includes(ambientService.searchState);text:typeof ambientService==="undefined"?"":ambientService.searchState==="loading"?(win.ru?"Поиск…":"Searching…"):ambientService.searchState==="empty"?(win.ru?"Город не найден":"City not found"):(win.ru?"Поиск недоступен. Проверьте подключение.":"Search unavailable. Check your connection.");color:theme.muted;Layout.fillWidth:true;wrapMode:Text.WordWrap}
                    Repeater {model:typeof ambientService!=="undefined"?ambientService.locations:[]
                        FluxButton {required property var modelData;text:modelData.displayName;Layout.fillWidth:true;onClicked:{settings.weatherOnboardingDone=true;settings.setWeatherPlace(modelData)}}
                    }
                    FluxButton {visible:!settings.weatherOnboardingDone&&!settings.weatherPlace.name;text:win.ru?"Настроить погоду позже":"Set up weather later";onClicked:settings.weatherOnboardingDone=true}
                    Label {text:win.ru?"Погода: Open-Meteo, модель текущих условий, обновление раз в 15 минут. Экранное время учитывает активность только в этом запуске FluxBar; простой больше минуты и заблокированный экран исключаются.":"Weather: Open-Meteo current-condition model, refreshed every 15 minutes. Screen time counts active use only during this FluxBar run; idle over one minute and locked desktops are excluded.";color:theme.muted;Layout.fillWidth:true;wrapMode:Text.WordWrap}
                    Repeater {model:[{key:"islandHover",ru:"Раскрывать при наведении",en:"Expand on hover"},{key:"islandGlow",ru:"Атмосферное свечение",en:"Ambient Glow"},{key:"islandIndicators",ru:"Живые индикаторы",en:"Live indicators"}]
                        FluxSwitch {required property var modelData;text:win.ru?modelData.ru:modelData.en;checked:settings.visual[modelData.key];onClicked:settings.setVisual(modelData.key,checked);Layout.fillWidth:true}
                    }
                    Loader {active:win.section===3;Layout.fillWidth:true;sourceComponent:Component {IslandEventSettings {}}}
                    Label {text:win.ru?"Карточки Bento Dashboard":"Bento Dashboard cards";color:theme.foreground;font.weight:Font.DemiBold}
                    Repeater {model:[{id:"codex",ru:"Лимиты Codex",en:"Codex limits"},{id:"happ",ru:"Happ VPN",en:"Happ VPN"},{id:"screen",ru:"Экранное время за этот запуск",en:"Screen time this run"},{id:"weather",ru:"Погода",en:"Weather"},{id:"calendar",ru:"Календарь",en:"Calendar"}]
                        FluxSwitch {required property var modelData;text:win.ru?modelData.ru:modelData.en;checked:settings.islandWidgets[modelData.id];onClicked:settings.setIslandWidget(modelData.id,checked);Layout.fillWidth:true}
                    }
                    Label {text:win.ru?"Материал островка":"Island material";color:theme.foreground}
                    FluxCombo {Layout.fillWidth:true;model:win.ru?["Автоматически","Desktop Glass","Adaptive Glass","Obsidian"]:["Automatic","Desktop Glass","Adaptive Glass","Obsidian"];currentIndex:settings.visual.islandMaterial;onActivated:settings.setVisual("islandMaterial",currentIndex)}
                    FluxSwitch {text:win.ru?"Соединить с верхней границей":"Attach to top edge";checked:settings.visual.islandAttached;onClicked:{settings.setVisual("islandAttached",checked);if(checked)settings.islandTopMargin=0} Layout.fillWidth:true}
                    Label {text:win.ru?"Поведение поверх приложений":"Behavior over applications";color:theme.foreground}
                    Label {text:win.ru?"Интенсивность пружины островка":"Island spring strength";color:theme.muted}
                    FluxSlider {Layout.fillWidth:true;from:0.5;to:1.5;stepSize:0.1;value:settings.visual.islandSpring;onMoved:settings.setVisual("islandSpring",value)}
                    FluxCombo {Layout.fillWidth:true;model:win.ru?["Всегда отображать","Только на рабочем столе","Компактно поверх приложений"]:["Always visible","Desktop only","Compact over applications"];currentIndex:settings.visual.islandBehavior;onActivated:settings.setVisual("islandBehavior",currentIndex)}
                    Repeater {model:[{key:"islandCompactness",ru:"Ширина музыкального режима",en:"Music width",min:0.8,max:1.15,step:0.05},{key:"islandCover",ru:"Размер компактной обложки",en:"Compact artwork size",min:26,max:30,step:1},{key:"pauseIdle",ru:"Возврат к часам после паузы, с (0 — выкл.)",en:"Idle after pause, seconds (0 = off)",min:0,max:600,step:15}]
                        ColumnLayout {required property var modelData;Layout.fillWidth:true
                            Label {text:(win.ru?modelData.ru:modelData.en)+" · "+Number(settings.visual[modelData.key]).toFixed(modelData.step<1?2:0);color:theme.muted;wrapMode:Text.WordWrap;Layout.fillWidth:true}
                            FluxSlider {Layout.fillWidth:true;from:modelData.min;to:modelData.max;stepSize:modelData.step;value:settings.visual[modelData.key];onMoved:settings.setVisual(modelData.key,value)}
                        }
                    }
                    FluxButton {objectName:"islandPreviewButton";enabled:settings.islandEnabled;text:islandController.expanded?(win.ru?"Свернуть островок":"Collapse island"):(win.ru?"Предпросмотр островка":"Preview island");onClicked:islandController.toggle()}
                    Label {text:win.ru?"Отображаемые виджеты":"Displayed widgets";color:theme.foreground;font.pixelSize:17}
                    FluxSwitch {text:win.ru?"Музыка · Windows Media Sessions":"Music · Windows Media Sessions";checked:settings.islandMusic;onClicked:settings.islandMusic=checked;Layout.fillWidth:true}
                    FluxSwitch {text:win.ru?"Часы и дата":"Time and date";checked:settings.islandClock;onClicked:settings.islandClock=checked;Layout.fillWidth:true}
                    FluxSwitch {text:win.ru?"Календарь при раскрытии":"Calendar when expanded";checked:settings.islandCalendar;onClicked:settings.islandCalendar=checked;Layout.fillWidth:true}
                    Label {text:(win.ru?"Размер · ":"Size · ")+settings.islandSize+"%";color:theme.foreground}
                    FluxSlider {from:80;to:130;stepSize:5;value:settings.islandSize;onMoved:settings.islandSize=Math.round(value);Layout.fillWidth:true}
                    Label {text:(win.ru?"Непрозрачность · ":"Opacity · ")+Math.round(settings.islandOpacity*100)+"%";color:theme.foreground}
                    FluxSlider {from:0.45;to:1;stepSize:0.05;value:settings.islandOpacity;onMoved:settings.islandOpacity=value;Layout.fillWidth:true}
                    Label {text:(win.ru?"Верхний отступ · ":"Top margin · ")+settings.islandTopMargin+" px";color:theme.foreground}
                    FluxSlider {from:0;to:100;stepSize:1;value:settings.islandTopMargin;onMoved:settings.islandTopMargin=Math.round(value);Layout.fillWidth:true}
                    Label {text:(win.ru?"Длительность анимации · ":"Animation duration · ")+settings.islandAnimation+(win.ru?" мс":" ms");color:theme.foreground}
                    FluxSlider {from:100;to:600;stepSize:20;value:settings.islandAnimation;onMoved:settings.islandAnimation=Math.round(value);Layout.fillWidth:true}
                    FluxSwitch {text:win.ru?"Скрывать при полноэкранном приложении":"Hide in fullscreen";checked:settings.islandHideFullscreen;onClicked:settings.islandHideFullscreen=checked;Layout.fillWidth:true}
                    FluxSwitch {enabled:!recovery.safeMode;text:win.ru?"Резервировать максимальную высоту капсулы":"Reserve maximum compact height";checked:settings.islandReserve;onClicked:settings.islandReserve=checked;Layout.fillWidth:true}
                    Label {text:win.ru?"Без музыки работает Smart Ambient. Наведение открывает сводку, нажатие — Bento Dashboard. Нажмите повторно или снаружи, чтобы свернуть.":"Smart Ambient stays active without music. Hover opens the preview; click opens Bento Dashboard. Click again or outside to collapse.";color:theme.muted;wrapMode:Text.WordWrap;Layout.fillWidth:true}
                    FluxSwitch {text:win.ru?"Разрешить часы и музыку на панели, когда островок выключен":"Allow clock and music on the bar while the island is off";checked:settings.islandReturnWidgets;onClicked:settings.islandReturnWidgets=checked;Layout.fillWidth:true}
                    FluxButton {text:win.ru?"Вернуть часы и музыку на панель":"Return clock and music to bar";Layout.fillWidth:true;onClicked:{settings.islandEnabled=false;settings.islandReturnWidgets=true;widgetManager.setEnabled("clock",true);widgetManager.setEnabled("music",true)}}
                    FluxButton {enabled:widgetManager.musicRequested;text:win.ru?"Выбрать медиасессию…":"Choose media session…";onClicked:win.detailsRequested("music")}
                }
                ColumnLayout {visible:win.section===4;Layout.fillWidth:true;spacing:14
                    Label {text:"Codex";font.pixelSize:19;font.weight:Font.DemiBold;color:theme.foreground}
                    FluxSwitch {text:win.ru?"Показывать реальные лимиты":"Show live rate limits";checked:win.enabled("codex");onClicked:widgetManager.setEnabled("codex",checked);Layout.fillWidth:true}
                    Label {text:Format.status(codex.state,win.ru);color:theme.muted;Layout.fillWidth:true;wrapMode:Text.WordWrap}
                    FluxField {text:settings.codexPath;placeholderText:win.ru?"Путь к codex.exe · автоопределение":"codex.exe path · automatic discovery";onEditingFinished:settings.codexPath=text.trim();Layout.fillWidth:true}
                    RowLayout {FluxButton {text:win.ru?"Обновить":"Refresh";enabled:win.enabled("codex")&&codex.state!=="loading";onClicked:codex.refresh()}
                        FluxButton {text:win.ru?"Открыть лимиты":"Open limits";onClicked:win.detailsRequested("codex")}
                    }
                    Label {text:win.ru?"Codex App Server использует штатную авторизацию Codex. FluxBar не читает токены. Обновление раз в 5 минут, только при включённом виджете.":"Codex App Server uses Codex sign-in. FluxBar does not read tokens. Updates run every 5 minutes while the widget is enabled.";color:theme.muted;Layout.fillWidth:true;wrapMode:Text.WordWrap}
                    Rectangle {Layout.fillWidth:true;height:1;color:"#353b46"}
                    Label {text:"Happ VPN";font.pixelSize:19;font.weight:Font.DemiBold;color:theme.foreground}
                    FluxSwitch {text:win.ru?"Включить мониторинг Happ":"Monitor Happ";checked:win.enabled("happ");onClicked:widgetManager.setEnabled("happ",checked);Layout.fillWidth:true}
                    Label {text:win.ru?"Доступны мониторинг процесса и TUN-интерфейса, быстрый запуск. Наличие процесса или TUN не доказывает VPN-соединение. Публичное управление Windows-клиентом не подтверждено.":"Process and TUN monitoring and quick launch are available. A process or TUN alone does not prove a VPN connection. A public Windows control interface is unconfirmed.";color:theme.muted;Layout.fillWidth:true;wrapMode:Text.WordWrap}
                    FluxButton {text:win.ru?"Открыть Happ":"Open Happ";onClicked:systemWidgets.openHapp()}
                }
                ColumnLayout {visible:win.section===5;Layout.fillWidth:true;spacing:14
                    FluxButton {text:win.ru?"Открыть Пуск Windows":"Open Windows Start";accent:true;onClicked:windowManager.openStartMenu()}
                    FluxSwitch {text:win.ru?"Скрытые значки Windows":"Windows hidden icons";checked:settings.visual.trayEnabled;onClicked:settings.setVisual("trayEnabled",checked);Layout.fillWidth:true}
                    FluxButton {objectName:"trayTestButton";text:win.ru?"Открыть скрытые значки":"Open hidden icons";enabled:settings.visual.trayEnabled&&typeof shellIntegration!=="undefined"&&!shellIntegration.busy;onClicked:shellIntegration.openTray()}
                    Label {text:typeof shellIntegration!=="undefined"?shellIntegration.status:"";visible:text.length>0;color:theme.muted;wrapMode:Text.WordWrap;Layout.fillWidth:true}
                    Label {text:win.ru?"Открывается оригинальная панель значков Windows через UI Automation. Собственная сетка, закрепления и размер значков не поддерживаются; настройки Explorer не меняются.":"Opens the original Windows icons panel via UI Automation. Custom grid, pinning and icon size are unsupported; Explorer settings remain unchanged.";color:theme.muted;wrapMode:Text.WordWrap;Layout.fillWidth:true}
                    FluxSwitch {text:win.ru?"Кнопка «Показать рабочий стол»":"Show Desktop button";checked:settings.visual.showDesktop;onClicked:settings.setVisual("showDesktop",checked);Layout.fillWidth:true}
                    FluxButton {objectName:"desktopTestButton";text:win.ru?"Показать / вернуть окна":"Show / restore windows";onClicked:windowManager.showDesktop()}
                    Label {text:win.ru?"Ширина области показа рабочего стола":"Show Desktop target width";color:theme.muted}
                    FluxSlider {Layout.fillWidth:true;from:8;to:28;stepSize:1;value:settings.visual.desktopWidth;onMoved:settings.setVisual("desktopWidth",Math.round(value))}
                    FluxSwitch {enabled:!recovery.safeMode;text:win.ru?"AppBar · резервировать рабочую область":"AppBar · reserve workspace";checked:settings.appBar;onClicked:settings.appBar=checked;Layout.fillWidth:true}
                    Label {text:panelController.appBarActive?(win.ru?"Рабочая область зарезервирована":"Workspace reserved"):(win.ru?"Независимая панель":"Independent bar");color:theme.muted}
                    FluxSwitch {objectName:"replaceOnLaunchSwitch";enabled:!recovery.safeMode;text:win.ru?"Заменять панель Windows при запуске FluxBar":"Replace Windows taskbar when FluxBar starts";checked:settings.replaceOnLaunch;onClicked:settings.replaceOnLaunch=checked;Layout.fillWidth:true}
                    Label {text:recovery.safeMode?(win.ru?"Безопасный режим: AppBar и замена заблокированы.":"Safe mode: AppBar and replacement are blocked."):(win.ru?"При запуске с заменой сначала выполняется проверка восстановления и подготовка Watchdog. При ошибке панель Windows остаётся доступной. Выход из FluxBar возвращает её.":"Replacement startup first checks recovery and arms Watchdog. Failure leaves Windows taskbar available. Exiting FluxBar restores it.");color:theme.muted;Layout.fillWidth:true;wrapMode:Text.WordWrap}
                    FluxButton {text:win.ru?"Проверить восстановление":"Test recovery";enabled:!recovery.busy&&!recovery.active;onClicked:recovery.validate()}
                    FluxButton {text:win.ru?"Включить экспериментальную замену…":"Enable experimental replacement…";enabled:!recovery.safeMode&&recovery.validated&&!recovery.busy&&!recovery.active;onClicked:replacementDialog.open()}
                    FluxButton {text:win.ru?"Вернуть панель Windows":"Restore Windows taskbar";onClicked:recovery.restore()}
                    Label {text:recovery.status;color:theme.muted;Layout.fillWidth:true;wrapMode:Text.WordWrap}
                    Label {text:win.ru?"Восстановление: FluxBar.exe --restore-taskbar\nБезопасный запуск: FluxBar.exe --safe-mode":"Restore: FluxBar.exe --restore-taskbar\nSafe start: FluxBar.exe --safe-mode";color:theme.muted;font.pixelSize:theme.tokens.caption;Layout.fillWidth:true;wrapMode:Text.WordWrap}
                }
                ColumnLayout {visible:win.section===7;Layout.fillWidth:true;spacing:14
                    ThemePreview {Layout.fillWidth:true}
                    Label {text:win.ru?"Интенсивность движения":"Motion intensity";color:theme.foreground}
                    FluxCombo {model:win.ru?["Выключены","Минимальные","Сбалансированные","Выразительные"]:["Off","Minimal","Balanced","Expressive"];currentIndex:settings.visual.motion;onActivated:settings.setVisual("motion",currentIndex);Layout.fillWidth:true}
                    Label {visible:theme.reducedMotion;text:win.ru?"Windows уменьшает движение: анимации отключены.":"Windows reduced motion is active: animations are disabled.";color:theme.warning;wrapMode:Text.WordWrap;Layout.fillWidth:true}
                    Repeater {model:[{key:"speed",ru:"Скорость",en:"Speed",min:0.5,max:2},{key:"spring",ru:"Пружинность",en:"Spring",min:1,max:5},{key:"zoom",ru:"Увеличение иконок",en:"Icon zoom",min:1,max:1.35}]
                        ColumnLayout {required property var modelData;Layout.fillWidth:true
                            Label {text:(win.ru?modelData.ru:modelData.en)+" · "+Number(settings.visual[modelData.key]).toFixed(2);color:theme.muted}
                            FluxSlider {from:modelData.min;to:modelData.max;value:settings.visual[modelData.key];onMoved:settings.setVisual(modelData.key,value);Layout.fillWidth:true}
                        }
                    }
                    Repeater {model:[{key:"neighbors",ru:"Реакция соседних иконок",en:"Neighbor response"},{key:"launchMotion",ru:"Анимации запуска",en:"Launch animations"},{key:"widgetMotion",ru:"Анимации виджетов",en:"Widget animations"},{key:"islandMotion",ru:"Трансформация островка",en:"Island transformations"}]
                        FluxSwitch {required property var modelData;text:win.ru?modelData.ru:modelData.en;checked:settings.visual[modelData.key];onClicked:settings.setVisual(modelData.key,checked);Layout.fillWidth:true}
                    }
                }
                ColumnLayout {visible:win.section===8;Layout.fillWidth:true;spacing:16
                    Label {text:win.ru?"Качество стекла":"Glass quality";color:theme.foreground;font.pixelSize:18}
                    FluxCombo {model:["Ultra","Balanced","Performance"];currentIndex:settings.visual.quality;onActivated:settings.setVisual("quality",currentIndex);Layout.fillWidth:true}
                    FluxSwitch {text:win.ru?"Сниженное энергопотребление":"Low power mode";checked:settings.visual.powerSaving;onClicked:settings.setVisual("powerSaving",checked);Layout.fillWidth:true}
                    FluxSwitch {text:win.ru?"Снижать качество при питании от батареи":"Reduce effects on battery";checked:settings.visual.batterySaving;onClicked:settings.setVisual("batterySaving",checked);Layout.fillWidth:true}
                    Label {text:theme.lowPower?(win.ru?"Активен экономичный режим: без бликов и теней, опрос системных данных и медиасессий раз в 5 секунд.":"Low power: highlights/shadows off, system/media polling every 5 seconds."):(win.ru?"Стандартный режим: системные показатели и медиасессии раз в 2 секунды.":"Normal mode: system/media polling every 2 seconds.");color:theme.muted;wrapMode:Text.WordWrap;Layout.fillWidth:true}
                    Label {text:win.ru?"Нет непрерывного захвата рабочего стола и бесконечных декоративных анимаций. Выключенные источники останавливаются, графики содержат до 90 реальных отсчётов в памяти.":"No continuous desktop capture or infinite decorative animation. Disabled sources stop; charts keep up to 90 real samples in memory.";color:theme.muted;wrapMode:Text.WordWrap;Layout.fillWidth:true}
                }
                ColumnLayout {visible:win.section===9;Layout.fillWidth:true;spacing:16
                    FluxBentoCard {Layout.fillWidth:true;implicitHeight:180
                        Column {width:parent.width;spacing:12
                            Label {text:win.ru?"Локально по умолчанию":"Local by default";color:theme.accent;font.pixelSize:20}
                            Label {text:win.ru?"FluxBar не записывает содержимое окон, нажатия клавиш или историю активности. Системные показатели, обложки и графики хранятся в памяти. Codex использует собственную авторизацию; Happ-конфигурация и подписки не читаются.":"FluxBar does not record window contents, keystrokes or activity history. System samples, artwork and charts stay in memory. Codex owns sign-in; Happ configuration and subscriptions are not read.";wrapMode:Text.WordWrap;width:parent.width;color:theme.muted}
                        }
                    }
                }
                ColumnLayout {visible:win.section===6;Layout.fillWidth:true;spacing:14
                    Label {text:"Make Windows yours.";color:theme.accent;font.pixelSize:24}
                    Label {text:"FluxBar 0.0.5 · C++20 / Qt Quick / Win32 / WinRT";color:theme.foreground}
                    Label {text:win.ru?"Системные показатели и медиасессии читаются локально. Авторизация внешних сервисов остаётся у соответствующих приложений. История активности и содержимое окон не записываются.":"System data and media sessions are read locally. External authentication stays with the respective apps. Window contents and activity history are not recorded.";color:theme.muted;Layout.fillWidth:true;wrapMode:Text.WordWrap}
                    Label {text:win.ru?"Файл настроек":"Settings file";color:theme.foreground}
                    TextEdit {text:settings.configPath;readOnly:true;selectByMouse:true;wrapMode:TextEdit.Wrap;color:theme.muted;Layout.fillWidth:true}
                }
                Label {visible:settings.errorDetails.length>0 && win.section===6;text:settings.errorDetails;color:theme.muted;Layout.fillWidth:true;wrapMode:Text.WordWrap}
                Label {visible:settings.error.length>0;text:settings.error;color:"#f5b7a6";Layout.fillWidth:true;wrapMode:Text.WordWrap}
                Item {Layout.preferredHeight:50}
            }
        }
    }
    WidgetCatalogWindow {id:catalog;onAdded:key=>{win.selectedInstanceId=key;win.section=10;catalog.dismiss()}}
    FluxDialog {id:resetDialog;anchors.centerIn:parent;modal:true;width:420;title:win.ru?"Восстановить настройки?":"Restore defaults?"
        Label {width:360;text:win.ru?"Будут восстановлены оформление и расположение виджетов.":"Appearance and widget layout will be reset.";color:theme.muted;wrapMode:Text.WordWrap}
        footer:RowLayout {spacing:8;FluxButton {text:win.ru?"Отмена":"Cancel";onClicked:resetDialog.close();Layout.fillWidth:true} FluxButton {text:win.ru?"Восстановить":"Restore";accent:true;onClicked:{settings.reset();resetDialog.close()}
Layout.fillWidth:true}}
    }
    FluxDialog {id:replacementDialog;anchors.centerIn:parent;modal:true;width:440;title:win.ru?"Экспериментальная замена":"Experimental replacement"
        Label {width:380;text:win.ru?"Панель Windows будет временно скрыта. Watchdog восстановит её при завершении FluxBar. Включить для этого сеанса?":"Windows taskbar will be hidden temporarily. Watchdog restores it when FluxBar exits. Enable for this session?";color:theme.muted;wrapMode:Text.WordWrap}
        footer:RowLayout {spacing:8;FluxButton {text:win.ru?"Отмена":"Cancel";onClicked:replacementDialog.close();Layout.fillWidth:true} FluxButton {text:win.ru?"Включить":"Enable";accent:true;onClicked:{shellIntegration.prepareReplacement();replacementDialog.close()}
Layout.fillWidth:true}}
    }
}
