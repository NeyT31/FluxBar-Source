import QtQuick
Row {
    id:strip
    property var entries:[]
    property string zone:"center"
    signal triggered(string typeId,string instanceId)
    signal settingsRequested(string instanceId)
    spacing:4
    ListModel {id:items}
    function sync(){let list=entries||[];for(let i=0;i<list.length;++i){let row=list[i],key=row.instanceId,found=-1;for(let j=i;j<items.count;++j)if(items.get(j).instanceKey===key){found=j;break}if(found<0)items.insert(i,{instanceKey:key,typeKey:row.typeId||row.id,allocatedWidth:Number(row.allocatedWidth||row.width||72),isCompact:!!row.compact});else{if(found!==i)items.move(found,i,1);items.setProperty(i,"allocatedWidth",Number(row.allocatedWidth||row.width||72));items.setProperty(i,"isCompact",!!row.compact)}}while(items.count>list.length)items.remove(items.count-1)}
    onEntriesChanged:sync()
    Component.onCompleted:sync()
    Repeater {model:items
        BarWidget {required property string instanceKey;required property string typeKey;required property real allocatedWidth;required property bool isCompact;instanceId:instanceKey;widgetId:typeKey;customWidth:allocatedWidth;compact:isCompact;zone:strip.zone;onTriggered:(type,id)=>strip.triggered(type,id);onSettingsRequested:key=>strip.settingsRequested(key)}
    }
}
