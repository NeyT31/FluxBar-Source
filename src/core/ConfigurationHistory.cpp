#include "ConfigurationHistory.h"
#include <QJsonDocument>
#include <QScopedValueRollback>

QJsonObject ConfigurationHistory::canonical(QJsonObject document){document["schema"]=1;return document;}
qint64 ConfigurationHistory::cost(const QJsonObject &document){
    // Conservative storage budget, not a claim about measured heap allocation.
    // QString/CBOR bookkeeping can cost more than compact UTF-8 JSON.
    return qint64(QJsonDocument(document).toJson(QJsonDocument::Compact).size())*2+256;
}
ConfigurationHistory::ConfigurationHistory(SettingsManager *settings,QObject *parent)
    :QObject(parent),m_settings(settings) {
    m_current=canonical(settings?settings->document():QJsonObject{});m_checkpoint=m_current;
    if(!settings){m_error="Settings store is not available";return;}
    connect(settings,&SettingsManager::changed,this,&ConfigurationHistory::observe);
    connect(settings,&SettingsManager::errorChanged,this,&ConfigurationHistory::errorChanged);
    connect(settings,&QObject::destroyed,this,[this]{emit changed();emit errorChanged();});
}
QString ConfigurationHistory::errorDetails() const {return !m_error.isEmpty()?m_error:m_settings?m_settings->errorDetails():QString("Settings store is not available");}
QString ConfigurationHistory::error() const {
    if(errorDetails().isEmpty())return {};
    if(m_error.isEmpty()&&m_settings)return m_settings->error();
    const bool ru=m_settings&&m_settings->language()=="ru";
    const auto details=errorDetails();
    if(details=="Settings store is not available")return ru?QStringLiteral("Хранилище настроек недоступно."):QStringLiteral("Settings store is not available.");
    if(details=="A configuration change is already in progress")return ru?QStringLiteral("Изменение конфигурации уже выполняется."):QStringLiteral("A configuration change is already in progress.");
    if(details=="Configuration changed in another editor during this action")return ru?QStringLiteral("Конфигурация изменена в другом редакторе. Его изменения сохранены."):QStringLiteral("Configuration changed in another editor. Its changes were preserved.");
    return ru?QStringLiteral("Не удалось изменить конфигурацию. Проверьте доступ к файлу настроек.")
        :QStringLiteral("Could not change the configuration. Check access to the settings file.");
}
bool ConfigurationHistory::fail(const QString &details){if(m_error!=details){m_error=details;emit errorChanged();}return false;}
void ConfigurationHistory::clearError(){if(!m_error.isEmpty()){m_error.clear();emit errorChanged();}}
void ConfigurationHistory::clear(QList<Snapshot> &stack){for(const auto &item:stack)m_retainedBytes-=item.bytes;stack.clear();}
void ConfigurationHistory::remember(QList<Snapshot> &stack,const QJsonObject &document){
    if(!stack.isEmpty()&&stack.last().document==document)return;
    const auto bytes=cost(document);stack.append({document,bytes});m_retainedBytes+=bytes;
}
ConfigurationHistory::Snapshot ConfigurationHistory::takeLast(QList<Snapshot> &stack){auto value=stack.takeLast();m_retainedBytes-=value.bytes;return value;}
void ConfigurationHistory::trim(){
    while(m_undo.size()+m_redo.size()>MaximumActions||m_retainedBytes>MaximumSnapshotBytes){
        auto &stack=m_undo.isEmpty()?m_redo:m_undo;
        if(stack.isEmpty())break;
        m_retainedBytes-=stack.first().bytes;stack.removeFirst();
    }
}
void ConfigurationHistory::observe(){
    if(m_applying||!m_settings)return;
    const auto next=canonical(m_settings->document());if(next==m_current)return;
    if(!m_groupActive){remember(m_undo,m_current);clear(m_redo);trim();}
    m_current=next;clearError();emit changed();
}
bool ConfigurationHistory::apply(const QJsonObject &target){
    if(!m_settings)return fail("Settings store is not available");
    if(m_applying)return fail("A configuration change is already in progress");
    const auto next=canonical(target);if(next==m_current){clearError();return true;}
    bool committed=false;
    {
        QScopedValueRollback<bool> guard(m_applying,true);
        committed=m_settings->commitDocument(next);
    }
    const auto actual=canonical(m_settings->document());
    if((committed&&actual!=next)||(!committed&&actual!=m_current)){
        // A synchronous external editor won during changed or errorChanged.
        // Keep its document and expose that new branch instead of overwriting it.
        const bool different=actual!=m_current,groupWasActive=m_groupActive;
        if(different){remember(m_undo,m_current);clear(m_redo);m_current=actual;trim();}
        m_groupActive=false;m_groupBase={};
        if(different||groupWasActive)emit changed();
        return fail("Configuration changed in another editor during this action");
    }
    if(!committed)return fail(m_settings->errorDetails().isEmpty()?QStringLiteral("Configuration could not be saved"):m_settings->errorDetails());
    m_current=actual;clearError();return true;
}
bool ConfigurationHistory::undo(){
    if(m_applying)return fail("A configuration change is already in progress");
    const bool pending=m_groupActive&&m_current!=m_groupBase;
    if(!m_settings)return false;
    if(!pending&&m_undo.isEmpty()){if(m_groupActive)endGroup();return false;}
    const auto target=pending?m_groupBase:m_undo.last().document,previous=m_current;
    if(!apply(target))return false;
    if(pending)clear(m_redo);else takeLast(m_undo);
    m_groupBase={};m_groupActive=false;
    remember(m_redo,previous);trim();emit changed();return true;
}
bool ConfigurationHistory::redo(){
    if(m_applying)return fail("A configuration change is already in progress");
    // A changed gesture is a new branch; redo is unavailable until it is
    // explicitly completed or cancelled. A read-only gesture may be closed.
    if(m_groupActive&&m_current!=m_groupBase)return false;
    if(!m_settings)return false;
    if(m_redo.isEmpty()){if(m_groupActive)endGroup();return false;}
    const auto target=m_redo.last().document,previous=m_current;
    if(!apply(target))return false;
    m_groupBase={};m_groupActive=false;
    takeLast(m_redo);remember(m_undo,previous);trim();emit changed();return true;
}
void ConfigurationHistory::checkpoint(){
    if(m_applying){fail("A configuration change is already in progress");return;}
    if(m_groupActive)endGroup();
    if(m_checkpoint==m_current){clearError();return;}
    m_checkpoint=m_current;clearError();emit changed();
}
bool ConfigurationHistory::rollback(){
    if(m_applying)return fail("A configuration change is already in progress");
    if(!m_settings)return fail("Settings store is not available");
    const auto previous=m_current;if(previous==m_checkpoint){if(m_groupActive)endGroup();clearError();return true;}
    if(!apply(m_checkpoint))return false;
    m_groupBase={};m_groupActive=false;
    remember(m_undo,previous);clear(m_redo);trim();emit changed();return true;
}
bool ConfigurationHistory::beginGroup(){
    if(m_applying)return fail("A configuration change is already in progress");
    if(!m_settings)return fail("Settings store is not available");
    if(m_groupActive)return true;
    m_groupBase=m_current;m_groupActive=true;clearError();emit changed();return true;
}
bool ConfigurationHistory::endGroup(){
    if(m_applying)return fail("A configuration change is already in progress");
    if(!m_groupActive)return true;
    if(m_current!=m_groupBase){remember(m_undo,m_groupBase);clear(m_redo);trim();}
    m_groupBase={};m_groupActive=false;clearError();emit changed();return true;
}
bool ConfigurationHistory::cancelGroup(){
    if(m_applying)return fail("A configuration change is already in progress");
    if(!m_groupActive)return true;
    if(!apply(m_groupBase))return false;
    m_groupBase={};m_groupActive=false;clearError();emit changed();return true;
}
