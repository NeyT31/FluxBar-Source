.pragma library
function status(code, ru) {
    const text = {
        ready:["Доступно","Available"], loading:["Обновление…","Updating…"], unavailable:["Данные недоступны","Data unavailable"],
        disabled:["Отключено","Disabled"], idle:["Нет медиасессий","No media sessions"], offline:["Нет подключения","Offline"],
        notPresent:["Батарея не установлена","No battery installed"], notInstalled:["Приложение не найдено","Application not found"],
        unverified:["Соединение не подтверждено","Connection unverified"], authRequired:["Войдите в Codex и повторите запрос","Sign in to Codex and retry"],
        timeout:["Время ожидания истекло","Request timed out"], protocolError:["Неподдерживаемый ответ сервера","Unsupported server response"]
        ,stale:["Сохранённые данные устарели","Cached data is stale"],unconfigured:["Требуется настройка","Setup required"],
        limited:["Достигнут предел","Limit reached"],error:["Ошибка источника","Source error"],partial:["Часть данных недоступна","Partial data"],
        warming:["Первый замер","First sample"],paused:["Приостановлено","Paused"],running:["Выполняется","Running"],finished:["Завершено","Finished"]
    }
    return (text[code] || text.unavailable)[ru ? 0 : 1]
}
function number(value, suffix) { return typeof value === "number" && value>=0 ? Math.round(value)+(suffix || "") : "—" }
function bytes(value,ru) { if(typeof value!=="number" || value<0) return "—"; if(value>=1073741824) return (value/1073741824).toFixed(1)+(ru ? " ГиБ" : " GiB"); return (value/1048576).toFixed(0)+(ru ? " МиБ" : " MiB") }
function speed(value,ru) { if(typeof value!=="number" || value<0) return "—"; if(value>=1048576) return (value/1048576).toFixed(1)+(ru ? " МиБ/с" : " MiB/s"); if(value>=1024) return (value/1024).toFixed(0)+(ru ? " КиБ/с" : " KiB/s"); return Math.round(value)+(ru ? " Б/с" : " B/s") }
function reset(value,ru) { return value>0 ? new Date(value*1000).toLocaleString(Qt.locale(ru ? "ru_RU" : "en_US"),"d MMM, HH:mm") : (ru ? "Не получено" : "Not provided") }
