// Wx.js - what the numbers of the forecast mean: words, pictures, skies, and the one line worth knowing on the road.
// No newer JavaScript than the unit's Qt 5.1 knows (ES5).
.pragma library

var WORDS = { 0: "Clear", 1: "Mostly clear", 2: "Partly cloudy", 3: "Overcast", 45: "Fog", 48: "Freezing fog", 51: "Light drizzle", 53: "Drizzle", 55: "Heavy drizzle",
    56: "Freezing drizzle", 57: "Freezing drizzle", 61: "Light rain", 63: "Rain", 65: "Heavy rain", 66: "Freezing rain", 67: "Freezing rain", 71: "Light snow", 73: "Snow", 75: "Heavy snow",
    77: "Snow grains", 80: "Light showers", 81: "Showers", 82: "Heavy showers", 85: "Snow showers", 86: "Heavy snow showers", 95: "Thunderstorm", 96: "Thunder and hail", 99: "Thunder and hail" }

function words(code, day) { return code === 0 && day ? "Sunny" : WORDS[code] || "" }

// core/weather.c has the same for the tile
function picture(code, day) {
    var d = day ? "day" : "night"
    switch (code) {
    case 0: return "clear-" + d
    case 1: return "mostly-clear-" + d
    case 2: return "partly-cloudy-" + d
    case 3: return "overcast"
    case 45: case 48: return "fog"
    case 51: case 53: case 55: return "overcast-drizzle"
    case 56: case 57: case 66: return "overcast-sleet"
    case 67: return "extreme-sleet"
    case 61: return "rain"
    case 63: return "overcast-rain"
    case 65: case 82: return "extreme-rain"
    case 71: case 77: return "snow"
    case 73: return "overcast-snow"
    case 75: case 86: return "extreme-snow"
    case 80: case 81: return "partly-cloudy-" + d + "-rain"
    case 85: return "partly-cloudy-" + d + "-snow"
    case 95: return "thunderstorms-overcast-rain"
    case 96: case 99: return "thunderstorms-hail"
    }
    return ""
}

function isSnow(code) { return (code >= 71 && code <= 77) || code === 85 || code === 86 }
function falls(code, temp) { return isSnow(code) ? "Snow" : code >= 51 ? "Rain" : temp < 0.5 ? "Snow" : "Rain" }
function isIce(code) { return code === 56 || code === 57 || code === 66 || code === 67 || code === 48 }

// top and bottom of the sky, all dark enough for white text on them
function sky(code, day, low) {
    if (code >= 95) return day ? ["#2b2d4a", "#4a4c74"] : ["#12132a", "#2b2c4c"]
    if (isSnow(code) || isIce(code)) return day ? ["#3f5a78", "#5f7890"] : ["#151f33", "#33445c"]
    if (code === 45) return day ? ["#46535d", "#697780"] : ["#171d24", "#37424c"]
    if (code >= 51) return day ? ["#28394c", "#4b6478"] : ["#0f1825", "#2a3a4c"]
    if (code === 3) return day ? ["#3a4f66", "#5f758a"] : ["#121a28", "#2c3a50"]
    if (low) return ["#2a3f7c", "#a35848"]            // the sun is near the horizon
    if (code === 2) return day ? ["#1f5488", "#457ba6"] : ["#0d1630", "#26365c"]
    return day ? ["#1458a0", "#2f7ab8"] : ["#080f2a", "#202e5c"]
}

var RAMP = [[-20, 0x9a, 0x9c, 0xff], [-8, 0x86, 0xb4, 0xff], [2, 0x7c, 0xd0, 0xff], [10, 0x84, 0xe3, 0xc6], [17, 0xc3, 0xe3, 0x72], [23, 0xff, 0xd3, 0x5c], [30, 0xff, 0xa0, 0x50], [38, 0xff, 0x76, 0x66]]
function hex(v) { var s = Math.round(v).toString(16); return s.length < 2 ? "0" + s : s }
function colour(c) {                                   // of a temperature
    var i = 0, a, b, k
    if (c <= RAMP[0][0]) c = RAMP[0][0]
    if (c >= RAMP[RAMP.length - 1][0]) c = RAMP[RAMP.length - 1][0]
    while (i < RAMP.length - 2 && c > RAMP[i + 1][0]) i++
    a = RAMP[i]; b = RAMP[i + 1]; k = (c - a[0]) / (b[0] - a[0])
    return "#" + hex(a[1] + (b[1] - a[1]) * k) + hex(a[2] + (b[2] - a[2]) * k) + hex(a[3] + (b[3] - a[3]) * k)
}

// the highest chance of rain in the hours a column stands for
function chance(hours, i, step) { var p = -1, k; for (k = i; k < i + step && k < hours.length; k++) p = Math.max(p, hours[k].prob); return p }

function num(v, other) { return typeof v === "number" ? v : other }
function at(list, i, other) { return list && i >= 0 && i < list.length ? num(list[i], other) : other }

// everything the screens show, from an answer of Open-Meteo; null if there is nothing in it for now
function build(data, air, fetched, now) {
    if (!data || !data.hourly || !data.hourly.time || !data.daily || !data.daily.time) return null
    var h = data.hourly, d = data.daily, c = data.current, m = { hours: [], days: [], soon: [], from: -1, zone: num(data.utc_offset_seconds, 0) }, i, k, q
    for (i = 0; i < h.time.length; i++) {
        if (typeof at(h.temperature_2m, i, null) !== "number") continue
        m.hours.push({ t: h.time[i], temp: h.temperature_2m[i], feels: at(h.apparent_temperature, i, h.temperature_2m[i]), code: at(h.weather_code, i, -1), day: at(h.is_day, i, 1) === 1,
                       prob: at(h.precipitation_probability, i, -1), mm: at(h.precipitation, i, 0), wind: at(h.wind_speed_10m, i, 0), gust: at(h.wind_gusts_10m, i, 0), dir: at(h.wind_direction_10m, i, 0),
                       uv: at(h.uv_index, i, 0), vis: at(h.visibility, i, -1) })
        if (h.time[i] <= now && now < h.time[i] + 3600) m.from = m.hours.length - 1
    }
    if (m.from < 0) return null                         // older than all it foretold
    for (i = 0; i < d.time.length; i++) {
        if (now >= d.time[i] + 86400 || typeof at(d.temperature_2m_max, i, null) !== "number") continue
        m.days.push({ t: d.time[i], code: at(d.weather_code, i, -1), hi: d.temperature_2m_max[i], lo: at(d.temperature_2m_min, i, d.temperature_2m_max[i]), rise: at(d.sunrise, i, 0), set: at(d.sunset, i, 0), uv: at(d.uv_index_max, i, 0),
                      mm: at(d.precipitation_sum, i, 0), prob: at(d.precipitation_probability_max, i, -1), snow: at(d.snowfall_sum, i, 0), wind: at(d.wind_speed_10m_max, i, 0), gust: at(d.wind_gusts_10m_max, i, 0), dir: at(d.wind_direction_10m_dominant, i, 0) })
    }
    if (!m.days.length) return null
    var x = m.hours[m.from], fresh = c && now - fetched < 2700 && now >= fetched - 600 && typeof c.temperature_2m === "number"
    m.fresh = !!fresh
    m.now = { temp: x.temp, feels: x.feels, code: x.code, day: x.day, wind: x.wind, gust: x.gust, dir: x.dir, uv: x.uv, vis: x.vis, mm: x.mm, hum: -1, press: -1, cloud: -1 }
    if (fresh) {
        m.now.temp = c.temperature_2m; m.now.feels = num(c.apparent_temperature, c.temperature_2m); m.now.code = num(c.weather_code, x.code); m.now.day = num(c.is_day, x.day ? 1 : 0) === 1
        m.now.wind = num(c.wind_speed_10m, x.wind); m.now.gust = num(c.wind_gusts_10m, x.gust); m.now.dir = num(c.wind_direction_10m, x.dir)
        m.now.hum = num(c.relative_humidity_2m, -1); m.now.press = num(c.pressure_msl, -1); m.now.cloud = num(c.cloud_cover, -1)
    }
    // today's range holds what is measured now
    m.days[0].hi = Math.max(m.days[0].hi, m.now.temp); m.days[0].lo = Math.min(m.days[0].lo, m.now.temp)
    q = data.minutely_15
    if (q && q.time && now - fetched < 5400)
        for (i = 0; i < q.time.length && m.soon.length < 12; i++) if (q.time[i] + 900 > now) m.soon.push({ t: q.time[i], mm: at(q.precipitation, i, 0) })
    m.wetSoon = false
    for (i = 0; i < m.soon.length; i++) if (m.soon[i].mm >= 0.1) m.wetSoon = true
    m.air = air && air.current ? air.current : null
    m.low = (m.days[0].rise && Math.abs(now - m.days[0].rise) < 2400) || (m.days[0].set && Math.abs(now - m.days[0].set) < 2400)
    m.sky = sky(m.now.code, m.now.day, m.low)
    m.lowest = 99; m.highest = -99
    for (i = 0; i < m.days.length; i++) { m.lowest = Math.min(m.lowest, m.days[i].lo); m.highest = Math.max(m.highest, m.days[i].hi) }
    return m
}

function about(s) {                                     // a time from now, no finer than the forecast is
    var q = Math.max(1, Math.round(s / 900))
    return q < 4 ? "about " + q * 15 + " min" : q < 6 ? "about an hour" : "about " + Math.round(q / 4) + " hours"
}

// the one line under the weather: what a driver would want to be told. say: { clock: f(t), speed: f(kmh), distance: f(m) }
function line(m, now, say) {
    var n = m.now, i, h, cold = n.temp, wet = n.mm > 0 || n.code >= 51, gust = n.gust, start = -1, stop = -1, later = -1, chance = 0
    var next = m.hours.slice(m.from, m.from + 13)
    for (i = 0; i < 4 && i < next.length; i++) { cold = Math.min(cold, next[i].temp); if (next[i].mm > 0) wet = true; gust = Math.max(gust, next[i].gust) }
    if (isIce(n.code) && n.code !== 48) return { icon: "warning", text: "Freezing rain: the roads can be very slippery", warn: true }
    if (n.code >= 95) return { icon: "warning", text: "Thunderstorm: lightning and sudden gusts", warn: true }
    if (cold <= 1 && (wet || n.hum >= 92 || n.code === 48)) return { icon: "ac_unit", text: "The roads may be icy", warn: true }
    if (n.vis >= 0 && n.vis < 1000 && (n.code === 45 || n.code === 48)) return { icon: "visibility", text: "Fog: you can see about " + say.distance(n.vis), warn: true }
    if (gust >= 62) return { icon: "air", text: "Strong gusts, up to " + say.speed(gust), warn: true }
    var what = falls(n.code, n.temp)
    if (m.soon.length > 1) {
        if (m.soon[0].mm >= 0.1) {
            for (i = 1; i < m.soon.length; i++) if (m.soon[i].mm < 0.1 && (i + 1 >= m.soon.length || m.soon[i + 1].mm < 0.1)) { stop = i; break }
            if (stop > 0) return { icon: "water_drop", text: what + " stops in " + about(m.soon[stop].t - now) }
            return { icon: "water_drop", text: what + " for the next " + Math.max(1, Math.round((m.soon.length - 1) / 4)) + " hours or more" }
        }
        for (i = 1; i < m.soon.length; i++) if (m.soon[i].mm >= 0.1) { start = i; break }
        if (start > 0) return { icon: "water_drop", text: what + " in " + about(m.soon[start].t - now) }
    }
    for (i = 1; i < next.length; i++) {
        h = next[i]; chance = Math.max(chance, h.prob)
        if (later < 0 && h.mm >= 0.2 && (h.prob < 0 || h.prob >= 40)) later = i
    }
    if (later > 0) return { icon: "water_drop", text: (isSnow(next[later].code) ? "Snow" : "Rain") + " from about " + say.clock(next[later].t) }
    if (n.code >= 51) return { icon: "", text: "" }
    if (chance < 25) return { icon: "check_circle", text: "Dry for the next 12 hours" }
    return { icon: "water_drop", text: "Up to " + chance + "% chance of rain in the next 12 hours" }
}

function air(m) {                                       // the European index, in the words of its makers
    var v = m.air ? num(m.air.european_aqi, -1) : -1
    if (v < 0) return null
    return { value: Math.round(v), words: v <= 20 ? "Good" : v <= 40 ? "Fair" : v <= 60 ? "Moderate" : v <= 80 ? "Poor" : v <= 100 ? "Very poor" : "Extremely poor" }
}
function uv(v) { return v < 3 ? "Low" : v < 6 ? "Moderate" : v < 8 ? "High" : v < 11 ? "Very high" : "Extreme" }
function compass(d) { return ["N", "NE", "E", "SE", "S", "SW", "W", "NW"][Math.round(d / 45) % 8] }

// a smooth line through values: points between them, parts for each step (Catmull-Rom)
function smooth(v, parts) {
    var out = [], i, k, a, b, c, d, t
    for (i = 0; i < v.length - 1; i++) {
        a = v[Math.max(0, i - 1)]; b = v[i]; c = v[i + 1]; d = v[Math.min(v.length - 1, i + 2)]
        for (k = 0; k < parts; k++) { t = k / parts; out.push(0.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t * t * t)) }
    }
    out.push(v[v.length - 1])
    return out
}
