function atmosphere(hour) {
    if(hour>=5&&hour<10)return {icon:"ambient-dawn",color:"#efbe89",ru:"Доброе утро",en:"Good morning"}
    if(hour>=10&&hour<17)return {icon:"ambient-day",color:"#b7dfc8",ru:"Хорошего дня",en:"Good afternoon"}
    if(hour>=17&&hour<22)return {icon:"ambient-dawn",color:"#c8a9df",ru:"Добрый вечер",en:"Good evening"}
    return {icon:"ambient-night",color:"#96b7e5",ru:"Спокойной ночи",en:"Good night"}
}
function condition(code,ru) {
    if(code===0)return ru?"Ясно":"Clear sky"
    if(code<=2)return ru?"Переменная облачность":"Partly cloudy"
    if(code===3)return ru?"Пасмурно":"Overcast"
    if(code===45||code===48)return ru?"Туман":"Fog"
    if(code>=51&&code<=67)return ru?"Дождь":"Rain"
    if(code>=71&&code<=77||code===85||code===86)return ru?"Снег":"Snow"
    if(code>=80&&code<=82)return ru?"Ливень":"Rain showers"
    if(code>=95)return ru?"Гроза":"Thunderstorm"
    return ru?"Погода":"Weather"
}
function weather(data,ru) {
    if(data.state==="ready")return Math.round(data.temperature)+"° · "+condition(data.code,ru)
    if(data.state==="loading")return ru?"Обновление погоды…":"Updating weather…"
    if(data.state==="unconfigured")return ru?"Выберите город в настройках":"Choose a city in settings"
    if(data.state==="disabled")return ru?"Погода выключена":"Weather disabled"
    return ru?"Погода недоступна":"Weather unavailable"
}
function activity(seconds,ru) {let minutes=Math.floor(seconds/60);return minutes>=60?Math.floor(minutes/60)+(ru?" ч ":" h ")+minutes%60+(ru?" мин":" min"):minutes+(ru?" мин":" min")}
