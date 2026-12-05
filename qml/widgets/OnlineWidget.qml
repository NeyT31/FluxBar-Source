import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"
import "../components/Format.js" as Format

Item {
    id:root
    property var entry:({})
    property bool interactive:true
    property var inputWindow:Window.window
    property bool windowAcceptsText:true
    readonly property bool textInputEnabled:interactive&&windowAcceptsText
    function refreshInputPolicy(){windowAcceptsText=!(inputWindow&&(inputWindow.flags&Qt.WindowDoesNotAcceptFocus))}
    onInputWindowChanged:refreshInputPolicy()
    Component.onCompleted:refreshInputPolicy()
    signal editorRequested()
    readonly property bool ru:settings.language==="ru"
    readonly property bool github:entry.typeId==="github"
    readonly property var reading:{const snapshot=onlineWidgetService.snapshot;return snapshot?onlineWidgetService.dataFor(entry.typeId,entry.settings||{},entry.instanceId||""):({state:"unavailable"})}
    implicitHeight:github?390:290
    implicitWidth:320
    ScrollView {
        id:scroll;anchors.fill:parent;clip:true;contentWidth:availableWidth
        ColumnLayout {
            width:scroll.availableWidth;spacing:10
            FluxButton {visible:root.interactive&&!root.textInputEnabled;text:root.ru?"Открыть редактор":"Open editor";Layout.fillWidth:true;onClicked:root.editorRequested()}
            RowLayout {Layout.fillWidth:true
                Label {text:Format.status(String(root.reading.state||"unavailable"),root.ru);color:root.reading.state==="ready"?theme.accent:theme.muted;font.pixelSize:11;Layout.fillWidth:true;wrapMode:Text.WordWrap}
                FluxButton {text:root.ru?"Обновить":"Refresh";enabled:root.interactive;onClicked:onlineWidgetService.refresh(root.entry.typeId)}
            }
            Label {visible:root.reading.state==="unconfigured";text:root.github?(root.ru?"Укажите owner/name репозиториев в параметрах экземпляра.":"Set owner/name repositories in this instance's settings."):(root.ru?"Выберите базовую валюту и валюты в параметрах экземпляра.":"Choose a base and currencies in instance settings.");color:theme.muted;font.pixelSize:11;Layout.fillWidth:true;wrapMode:Text.WordWrap}
            ColumnLayout {visible:!root.github;Layout.fillWidth:true;spacing:10
                Label {text:String(root.reading.source||"")+" · "+String(root.reading.asOf||"");color:theme.accent;font.pixelSize:12;Layout.fillWidth:true}
                Label {text:root.ru?"Справочный дневной курс. История — реальные фиксации; Банк России накапливается в локальном кэше.":"Daily reference rates. History contains real fixings; Bank of Russia history accumulates in the local cache.";color:theme.muted;font.pixelSize:10;wrapMode:Text.WordWrap;Layout.fillWidth:true}
                Repeater {model:root.reading.items||[]
                    ColumnLayout {required property var modelData;Layout.fillWidth:true;spacing:4
                        RowLayout {Layout.fillWidth:true
                            Label {text:"1 "+String(modelData.base)+" → "+(modelData.state==="ready"?Number(modelData.value).toLocaleString(Qt.locale(), 'f',4):"—")+" "+String(modelData.currency);font.pixelSize:15;color:theme.foreground;Layout.fillWidth:true}
                            Label {text:modelData.changePercent!==undefined?(modelData.changePercent>0?"+":"")+Number(modelData.changePercent).toFixed(2)+"%":"—";font.pixelSize:11;color:theme.muted}
                        }
                        FluxSparkline {Layout.fillWidth:true;Layout.preferredHeight:54;values:(modelData.history||[]).map(point=>point.value);lineColor:theme.accent}
                    }
                }
                Label {text:(root.ru?"Загружено: ":"Fetched: ")+String(root.reading.fetchedAt||"—");font.pixelSize:10;color:theme.muted;wrapMode:Text.Wrap;Layout.fillWidth:true}
            }
            ColumnLayout {visible:root.github;Layout.fillWidth:true;spacing:10
                Label {text:root.ru?"Токен хранится только в Windows Credential Manager. Для личных уведомлений нужен classic PAT с notifications scope.":"The token is stored only in Windows Credential Manager. Personal notifications require a classic PAT with notifications scope.";font.pixelSize:10;color:theme.muted;wrapMode:Text.Wrap;Layout.fillWidth:true}
                RowLayout {Layout.fillWidth:true
                    FluxField {id:token;Layout.fillWidth:true;echoMode:TextInput.Password;placeholderText:root.ru?"Токен GitHub":"GitHub token";enabled:root.textInputEnabled;maximumLength:1024;selectByMouse:true}
                    FluxButton {text:root.ru?"Сохранить":"Save";enabled:root.interactive&&token.text.length>0;onClicked:if(onlineWidgetService.setGitHubToken(token.text))token.clear()}
                }
                FluxButton {text:root.ru?"Удалить сохранённый токен":"Remove saved token";visible:onlineWidgetService.hasToken;enabled:root.interactive;onClicked:onlineWidgetService.clearGitHubToken()}
                Label {visible:!!onlineWidgetService.error;text:root.ru?"Не удалось сохранить данные. Проверьте доступ к хранилищу Windows и кэшу.":"Could not save reading. Check Windows credentials and cache access.";font.pixelSize:11;color:theme.warning;Layout.fillWidth:true;wrapMode:Text.WordWrap}
                Label {text:root.reading.remaining>=0?(root.ru?"Осталось API-запросов: ":"API requests remaining: ")+root.reading.remaining+"/"+root.reading.limit:"";font.pixelSize:10;color:theme.muted;Layout.fillWidth:true}
                Repeater {model:root.reading.repositories||[]
                    ColumnLayout {id:repo;required property var modelData;Layout.fillWidth:true;spacing:6
                        FluxButton {text:String(repo.modelData.name);Layout.fillWidth:true;enabled:root.interactive&&!!repo.modelData.url;onClicked:onlineWidgetService.openLink(repo.modelData.url)}
                        Label {text:Format.status(String(repo.modelData.state),root.ru)+(repo.modelData.httpStatus>=400?" · HTTP "+repo.modelData.httpStatus:"");font.pixelSize:10;color:theme.muted;Layout.fillWidth:true}
                        Repeater {model:[{kind:"pulls",name:"PR"},{kind:"issues",name:root.ru?"Задачи":"Issues"},{kind:"actions",name:"Actions"}]
                            ColumnLayout {id:group;required property var modelData;Layout.fillWidth:true;spacing:3
                                Label {text:group.modelData.name+" · "+((repo.modelData[group.modelData.kind]||[]).length)+(repo.modelData[group.modelData.kind+"Limited"]?"+":"")+" · "+Format.status(String(repo.modelData[group.modelData.kind+"State"]||"loading"),root.ru);font.pixelSize:10;color:theme.accent;Layout.fillWidth:true}
                                Repeater {model:repo.modelData[group.modelData.kind]||[]
                                    FluxButton {required property var modelData;Layout.fillWidth:true;text:String(modelData.title)+(modelData.conclusion?" · "+modelData.conclusion:"");enabled:root.interactive&&!!modelData.url;onClicked:onlineWidgetService.openLink(modelData.url)}
                                }
                            }
                        }
                    }
                }
                Label {visible:!!(root.entry.settings||{}).includeNotifications;text:(root.ru?"Личные уведомления · ":"Personal notifications · ")+Format.status(String(root.reading.notificationState),root.ru);color:theme.accent;font.pixelSize:11;Layout.fillWidth:true}
                Repeater {model:root.reading.notifications||[]
                    FluxButton {required property var modelData;Layout.fillWidth:true;text:String(modelData.title);enabled:root.interactive&&!!modelData.url;onClicked:onlineWidgetService.openLink(modelData.url)}
                }
                Label {text:root.ru?"Списки ограничены 20 записями (Actions — 5), знаком + отмечено возможное продолжение. Максимум 8 репозиториев на общий источник.":"Lists are limited to 20 entries (Actions: 5); + indicates more results. Up to 8 repositories share this source.";font.pixelSize:10;color:theme.muted;Layout.fillWidth:true;wrapMode:Text.WordWrap}
            }
        }
    }
}
