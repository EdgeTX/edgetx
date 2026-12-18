-- EdgeTX internal GPS diagnostics. Install in /SCRIPTS/TOOLS.
local filename, logError, logStoppedAt
local nextLog = 0

local function number(value, divisor)
  if type(value) == "number" and value == value then
    return value / (divisor or 1)
  end
end

local function display(value, fmt)
  if value == nil then return "-" end
  return string.format(fmt, value)
end

local function readGps()
  if type(getTxGPS) ~= "function" then return nil end
  local raw = getTxGPS()
  if type(raw) ~= "table" then return nil end
  local data = {
    fix = raw.fix == true,
    sats = number(raw.numsat),
  }
  if data.fix then
    data.lat = number(raw.lat)
    data.lon = number(raw.lon)
    data.alt = number(raw.alt, 10)
    data.speed = number(raw.speed, 10)
    data.course = number(raw.heading, 10)
    if type(raw.hdop) == "number" and raw.hdop > 0 then
      data.hdop = number(raw.hdop, 100)
    end
  end
  return data
end

local function append(path, mode, line)
  local file, err = io.open(path, mode)
  if not file then return nil, err end
  local result, writeError = io.write(file, line)
  io.close(file)
  return result, writeError
end

local function startLog(now)
  local d = getDateTime()
  local path = string.format("/LOGS/EdgeTX-GPS-%04d%02d%02d-%02d%02d%02d-%u.csv",
    d.year, d.mon, d.day, d.hour, d.min, d.sec, now)
  local header = "time_s,api_available,fix_reported,satellites_used,latitude_deg,longitude_deg,altitude_m,speed_m_s,course_deg,hdop\n"
  local ok, err = append(path, "w", header)
  if ok then
    filename, logError, nextLog = path, nil, now
  else
    logError = err or "Cannot open log"
  end
end

local function csv(value, fmt)
  if value == nil then return "" end
  return string.format(fmt, value)
end

local function writeLog(now, data)
  local d = data or {}
  local fields = {
    tostring(getRtcTime()), data and "1" or "0", data and (d.fix and "1" or "0") or "",
    csv(d.sats, "%d"), csv(d.lat, "%.6f"), csv(d.lon, "%.6f"),
    csv(d.alt, "%.1f"), csv(d.speed, "%.1f"), csv(d.course, "%.1f"), csv(d.hdop, "%.2f"),
  }
  local ok, err = append(filename, "a", table.concat(fields, ",") .. "\n")
  if ok then
    nextLog = now + 100
  else
    filename, logError = nil, err or "Write failed"
  end
end

local page, firstRow = 1, 1
local width, height = LCD_W or 480, LCD_H or 320
local colorDisplay = type(lcd.RGB) == "function" and type(lcd.sizeText) == "function"
local rowsPerPage
local settingsPerPage
local selectedSv
local skyGeometry
local pageNames = {"Overview", "Satellites", "Sky plot", "Settings"}
local systems = {
  [0] = {"GPS", "G"}, [1] = {"SBAS", "S"}, [2] = {"Galileo", "E"},
  [3] = {"BeiDou", "C"}, [4] = {"IMES", "I"}, [5] = {"QZSS", "J"},
  [6] = {"GLONASS", "R"}, [7] = {"NavIC", "N"},
}
local qualityNames = {
  [0] = "No signal", "Searching", "Acquired", "Unusable",
  "Code lock", "Code/carrier", "Code/carrier", "Code/carrier",
}
local snapshot, sequence, nextRead
local satellites = {}

local function readSatellites(now)
  if nextRead and now < nextRead and nextRead - now <= 50 then return end
  nextRead = now + 50
  snapshot = type(getTxGPSSatellites) == "function" and getTxGPSSatellites(sequence) or nil
  if not snapshot or not snapshot.fresh then
    sequence, satellites, skyGeometry = nil, {}, nil
  elseif snapshot.satellites then
    sequence, satellites, skyGeometry = snapshot.sequence, snapshot.satellites, nil
    table.sort(satellites, function(a, b)
      if a.used ~= b.used then return a.used end
      if a.cn0 ~= b.cn0 then return a.cn0 > b.cn0 end
      if a.gnssId ~= b.gnssId then return a.gnssId < b.gnssId end
      return a.svId < b.svId
    end)
  end

end

local function satStatus()
  if type(getTxGPSSatellites) ~= "function" then return "Firmware has no NAV-SAT Lua API" end
  if not snapshot then return "Waiting for UBX NAV-SAT" end
  if not snapshot.fresh then return string.format("NAV-SAT stale  (%.1fs old)", snapshot.ageMs / 1000) end
  local limited = snapshot.truncated and string.format("  |  %d retained", snapshot.count) or ""
  return string.format("%d reported  |  %d used  |  %.1fs old%s",
    snapshot.reported, snapshot.used, snapshot.ageMs / 1000, limited)
end

local onOff = {0, 1}
local settingsRows = {
  {"rate", "Navigation rate", {1, 2, 5, 10}},
  {"baud", "GPS UART baud", {115200, 230400}},
  {"gps", "GPS", onOff}, {"galileo", "Galileo", onOff},
  {"beidou", "BeiDou", onOff}, {"glonass", "GLONASS", onOff},
  {"qzss", "QZSS", onOff}, {"sbas", "SBAS", onOff},
}

local settingsRow, settingsChoice = 1, 1
local settingsData, settingsNotice, nextSettingsRead
local editing = false

local function readSettings(now)
  if nextSettingsRead and now < nextSettingsRead and nextSettingsRead - now <= 25 then return end
  nextSettingsRead = now + 25
  settingsData = type(getTxGPSConfig) == "function" and getTxGPSConfig() or nil
end

local function appliedSetting(key)
  if not settingsData or not settingsData.fresh then return nil end
  if key == "baud" or key == "rate" then return settingsData[key] end
  if not settingsData.constellations then return nil end
  local enabled = settingsData.constellations[key]
  if enabled == nil then return nil end
  return enabled and 1 or 0
end

local function settingText(key, value)
  if value == nil then return "-" end
  if key == "rate" then return string.format("%g Hz", value) end
  if key == "baud" then return string.format("%d", value) end
  return value == 1 and "On" or "Off"
end

local function handleSettings(event)
  local row = settingsRows[settingsRow]
  local advance = event == EVT_VIRTUAL_NEXT or
                  (EVT_VIRTUAL_NEXT_REPT and event == EVT_VIRTUAL_NEXT_REPT)
  local reverse = event == EVT_VIRTUAL_PREV or
                  (EVT_VIRTUAL_PREV_REPT and event == EVT_VIRTUAL_PREV_REPT)
  if advance or reverse then
    local step = advance and 1 or -1
    if editing then
      settingsChoice = (settingsChoice - 1 + step) % #row[3] + 1
    else
      settingsRow = (settingsRow - 1 + step) % #settingsRows + 1
    end
  elseif event == EVT_VIRTUAL_ENTER and settingsData and settingsData.connected and
         not settingsData.pending and type(setTxGPSConfig) == "function" then
    if editing then
      if setTxGPSConfig(row[1], row[3][settingsChoice]) then
        settingsNotice = nil
        nextSettingsRead = nil
      else
        settingsNotice = "Request rejected by EdgeTX"
      end
      editing = false
    elseif settingsData.fresh then
      settingsChoice, settingsNotice = 1, nil
      local current = appliedSetting(row[1])
      for i, value in ipairs(row[3]) do
        if value == current then settingsChoice = i end
      end
      editing = true
    end
  end
end

local function satId(sat)
  return sat.gnssId * 256 + sat.svId
end

local function activeSatellite()
  for _, sat in ipairs(satellites) do
    if satId(sat) == selectedSv then return sat end
  end
  return satellites[1]
end

local function satelliteName(sat, short)
  local system = systems[sat.gnssId]
  if short then return (system and system[2] or "?") .. sat.svId end
  return (system and system[1] or "GNSS") .. " " .. sat.svId
end

local function tracking(sat)
  if sat.health == 2 then return "Unhealthy" end
  return qualityNames[sat.quality] or "-"
end

local function plotPoints(cx, cy, radius)
  if skyGeometry and skyGeometry.cx == cx and skyGeometry.cy == cy and
     skyGeometry.radius == radius then return skyGeometry.points end
  local points = {}
  for _, sat in ipairs(satellites) do
    if sat.elevation and sat.azimuth and sat.elevation >= 0 then
      local angle = math.rad(sat.azimuth)
      local distance = (90 - sat.elevation) * radius / 90
      points[#points + 1] = {
        x = math.floor(cx + distance * math.sin(angle) + 0.5),
        y = math.floor(cy - distance * math.cos(angle) + 0.5),
        radius = 2 + math.min(4, math.floor(sat.cn0 / 10)),
        sat = sat,
      }
    end
  end
  skyGeometry = {cx = cx, cy = cy, radius = radius, points = points}
  return points
end

local function clampRow(row, total, visible)
  return math.max(1, math.min(row, math.max(1, total - visible + 1)))
end

local firstSetting = 1
local function showSetting()
  firstSetting = math.min(firstSetting, settingsRow)
  firstSetting = math.max(firstSetting, settingsRow - settingsPerPage + 1)
end

local function toggleLog(now)
  if filename then
    filename, logStoppedAt = nil, now
  else
    logStoppedAt = nil
    startLog(now)
  end
end

local palette, layout
local touchTargets, dragY = {}, nil
local firstOverviewTap, overviewTaps = nil, 0
local function registerOverviewPress(now)
  if not firstOverviewTap or now < firstOverviewTap or now - firstOverviewTap > 120 then
    firstOverviewTap, overviewTaps = now, 0
  end
  overviewTaps = overviewTaps + 1
  if overviewTaps == 3 then
    firstOverviewTap, overviewTaps = nil, 0
    toggleLog(now)
  end
end

if colorDisplay then
  palette = {
    bg = lcd.RGB(0x0B1421), bar = lcd.RGB(0x101D2F),
    panel = lcd.RGB(0x15253A), alternate = lcd.RGB(0x192A41),
    edge = lcd.RGB(0x2A4058), text = lcd.RGB(0xEDF5FC),
    muted = lcd.RGB(0xA7BED4), teal = lcd.RGB(0x5EEBD0),
    tealPanel = lcd.RGB(0x164441), amber = lcd.RGB(0xFFC070),
  }
  local margin = math.max(8, math.min(24, math.floor(width * 0.028)))
  local tabY, tabH = 4, height >= 300 and 34 or 28
  layout = {
    x = margin, w = width - 2 * margin, tabY = tabY, tabH = tabH,
    y = tabY + tabH + 6, bottom = height - 8,
    compact = width < 400, gap = width < 400 and 6 or 8,
  }
  layout.h = layout.bottom - layout.y
  layout.satRow = height >= 360 and 29 or 22
  layout.settingsRow = height >= 360 and 29 or 24
  rowsPerPage = math.max(1, math.floor((layout.h - 54) / layout.satRow))
  settingsPerPage = math.max(1, math.floor((layout.h - 72) / layout.settingsRow))
else
  rowsPerPage = math.max(1, math.floor((height - 22) / 9))
  settingsPerPage = rowsPerPage
end

local smallFont = SMLSIZE or 0
local captionFont = TINSIZE or smallFont
local valueFont = MIDSIZE or 0

local function text(x, y, w, h, value, font, color, centered)
  local label = tostring(value)
  local tw, th = lcd.sizeText(label, font)
  if tw > w and font ~= captionFont then
    font = captionFont
    tw, th = lcd.sizeText(label, font)
  end
  if tw > w then
    repeat
      label = label:sub(1, -2)
      tw = lcd.sizeText(label .. "...", font)
    until tw <= w or #label == 0
    label = label .. "..."
  end
  local px = centered and (x + math.max(0, math.floor((w - tw) / 2))) or x
  lcd.drawText(px, y + math.max(0, math.floor((h - th) / 2)), label, font + color)
end

local function fill(x, y, w, h, color)
  if w > 0 and h > 0 then lcd.drawFilledRectangle(x, y, w, h, color) end
end

local function target(x, y, w, h, action, value)
  touchTargets[#touchTargets + 1] = {x, y, w, h, action, value}
end

local function button(x, y, w, h, label, action, value, selected)
  fill(x, y, w, h, selected and palette.tealPanel or palette.panel)
  text(x + 3, y, w - 6, h, label, smallFont, selected and palette.teal or palette.text, true)
  target(x, y, w, h, action, value)
end

local function drawColorTabs()
  local l, p = layout, palette
  fill(0, 0, width, height, p.bg)

  local tabWidth = math.floor(l.w / #pageNames)
  for i, label in ipairs(pageNames) do
    local x = l.x + (i - 1) * tabWidth
    local w = (i == #pageNames and l.w - (i - 1) * tabWidth or tabWidth) - 2
    button(x, l.tabY, w, l.tabH, label, "page", i, i == page)
    if i == page then fill(x, l.tabY + l.tabH - 2, w, 2, p.teal) end
    if i == 1 and filename then
      lcd.drawFilledCircle(x + w - 7, l.tabY + 6, 2, p.amber)
    end
  end
end

local function drawColorOverview(data, now)
  local l, p = layout, palette
  local d = data or {}
  local fresh = snapshot and snapshot.fresh
  local fix = d.fix and "Fix reported" or (data and "No fix reported" or "GPS offline")
  local statusW = math.floor(l.w / 2)
  text(l.x, l.y, statusW, 18, fix, smallFont, d.fix and p.teal or p.amber)
  local logStatus = logError and "CSV write error" or
                    (filename and "CSV recording" or
                    (logStoppedAt and now >= logStoppedAt and now - logStoppedAt < 200 and "CSV stopped"))
  if logStatus then
    text(l.x + statusW, l.y, l.w - statusW, 18, logStatus, captionFont, p.amber, true)
  end
  local metrics = {
    {"Used", display(d.sats, "%d")},
    {"Reported", display(fresh and snapshot.reported or nil, "%d")},
    {"Peak dB-Hz", display(fresh and snapshot.maxCn0 > 0 and snapshot.maxCn0 or nil, "%d")},
  }
  local cardY = l.y + 20
  local cardW = math.floor((l.w - l.gap * 2) / 3)
  local cardH = math.max(38, math.min(68, math.floor(l.h * 0.31)))
  for i, metric in ipairs(metrics) do
    local x = l.x + (i - 1) * (cardW + l.gap)
    local w = i == 3 and l.x + l.w - x or cardW
    fill(x, cardY, w, cardH, p.panel)
    text(x + 8, cardY + 2, w - 16, 17, metric[1], captionFont, p.muted)
    text(x + 8, cardY + 17, w - 16, cardH - 18, metric[2], valueFont, i == 1 and p.teal or p.text)
  end
  local y = cardY + cardH + l.gap
  local h = l.bottom - y - 20
  fill(l.x, y, l.w, h, p.panel)
  local cells = {
    {"Latitude", display(d.lat, "%.6f")}, {"Longitude", display(d.lon, "%.6f")},
    {"Altitude", display(d.alt, "%.1f m")}, {"Speed", display(d.speed, "%.1f m/s")},
    {"Course", display(d.course, "%.1f deg")}, {"HDOP", display(d.hdop, "%.2f")},
  }
  local cellH = math.floor(h / 3)
  for i, cell in ipairs(cells) do
    local col = (i - 1) % 2
    local x = l.x + 8 + col * math.floor(l.w / 2)
    local yy = y + math.floor((i - 1) / 2) * cellH
    local cellW = math.floor(l.w / 2) - 15
    local nameW = math.floor(cellW * 0.42)
    text(x, yy, nameW, cellH, cell[1], captionFont, p.muted)
    text(x + nameW, yy, cellW - nameW, cellH, cell[2], smallFont, p.text)
  end
  local satAge = fresh and string.format("NAV-SAT updated %.1fs ago", snapshot.ageMs / 1000) or satStatus()
  text(l.x, l.bottom - 19, l.w, 18, satAge, captionFont, fresh and p.muted or p.amber)
end

local function drawColorList()
  local l, p = layout, palette
  local y = l.y + 20
  text(l.x, l.y, l.w, 18, satStatus(), smallFont,
       snapshot and snapshot.fresh and p.muted or p.amber)
  if #satellites == 0 then return end

  local labelW = math.floor(l.w * 0.29)
  local meterW = math.floor(l.w * (l.compact and 0.30 or 0.31))
  local usedW = math.floor(l.w * 0.14)
  local col2 = l.x + labelW
  local col3 = col2 + meterW
  local col4 = col3 + usedW
  fill(l.x, y, l.w, 20, p.bar)
  text(l.x + 6, y, labelW - 10, 20, "Satellite", captionFont, p.muted)
  text(col2, y, meterW, 20, "C/N0 dB-Hz", captionFont, p.muted)
  text(col3, y, usedW, 20, "Use", captionFont, p.muted)
  text(col4, y, l.x + l.w - col4, 20, "Elev / Az", captionFont, p.muted)
  local last = math.min(#satellites, firstRow + rowsPerPage - 1)
  local active = activeSatellite()
  for i = firstRow, last do
    local sat = satellites[i]
    local yy = y + 20 + (i - firstRow) * l.satRow
    fill(l.x, yy, l.w, l.satRow - 1, sat == active and p.tealPanel or (i % 2 == 0 and p.alternate or p.panel))
    text(l.x + 6, yy, labelW - 10, l.satRow, satelliteName(sat, l.compact), smallFont, p.text)
    local trackW = meterW - 30
    local trackY = yy + math.floor(l.satRow / 2) - 2
    fill(col2, trackY, trackW, 4, p.edge)
    fill(col2, trackY, math.floor(trackW * math.min(sat.cn0, 50) / 50), 4, sat.used and p.teal or p.muted)
    text(col2 + trackW + 3, yy, 24, l.satRow, sat.cn0 > 0 and sat.cn0 or "-", captionFont, p.text)
    text(col3, yy, usedW, l.satRow, sat.used and "Used" or "-", captionFont, sat.used and p.teal or p.muted)
    text(col4, yy, l.x + l.w - col4 - 3, l.satRow,
         display(sat.elevation, "%d") .. " / " .. display(sat.azimuth, "%d"), captionFont, p.text)
    target(l.x, yy, l.w, l.satRow, "satellite", satId(sat))
  end
  local detail = active and satelliteName(active) .. "  " .. tracking(active) or ""
  text(l.x, l.bottom - 14, math.floor(l.w * 0.7), 14, detail, captionFont, p.muted)
  text(l.x + math.floor(l.w * 0.7), l.bottom - 14, math.floor(l.w * 0.3), 14,
       firstRow .. "-" .. last .. " / " .. #satellites, captionFont, p.muted, true)
end

local function drawColorSky()
  local l, p = layout, palette
  local legendW = math.floor(l.w * (l.compact and 0.39 or 0.34))
  local plotW = l.w - legendW - l.gap
  local legendX = l.x + plotW + l.gap
  fill(l.x, l.y, plotW, l.h, p.panel)
  fill(legendX, l.y, legendW, l.h, p.panel)
  local cx = l.x + math.floor(plotW / 2)
  local cy = l.y + math.floor(l.h / 2)
  local r = math.floor(math.min(plotW - 32, l.h - 38) / 2)
  for i = 1, 3 do lcd.drawCircle(cx, cy, math.floor(r * i / 3), p.edge) end
  lcd.drawLine(cx - r, cy, cx + r, cy, SOLID or 255, p.edge)
  lcd.drawLine(cx, cy - r, cx, cy + r, SOLID or 255, p.edge)
  text(cx - 9, cy - r - 17, 18, 16, "N", captionFont, p.muted, true)
  text(cx - 9, cy + r + 1, 18, 16, "S", captionFont, p.muted, true)
  text(cx - r - 15, cy - 8, 14, 16, "W", captionFont, p.muted, true)
  text(cx + r + 1, cy - 8, 14, 16, "E", captionFont, p.muted, true)

  local points = plotPoints(cx, cy, r)
  local active = activeSatellite()
  for i = #points, 1, -1 do
    local point = points[i]
    if point.sat.used then
      lcd.drawFilledCircle(point.x, point.y, point.radius, p.teal)
    else
      lcd.drawCircle(point.x, point.y, point.radius, p.muted)
    end
    if point.sat == active then lcd.drawCircle(point.x, point.y, point.radius + 2, p.amber) end
  end
  if #points > 0 then target(l.x, l.y, plotW, l.h, "plot", points) end

  local x, w = legendX + 8, legendW - 16
  text(x, l.y + 5, w, 21, #points .. " plotted", smallFont, p.text)
  text(x, l.y + 27, w, 17, "Filled = used", captionFont, p.teal)
  text(x, l.y + 44, w, 17, "Size = signal", captionFont, p.muted)
  fill(x, l.y + 65, w, 1, p.edge)
  if active then
    text(x, l.y + 70, w, 20, satelliteName(active), smallFont, p.text)
    text(x, l.y + 91, w, 17, active.cn0 > 0 and (active.cn0 .. " dB-Hz") or "No signal", captionFont, p.teal)
    text(x, l.y + 108, w, 17,
         display(active.elevation, "%d") .. " / " .. display(active.azimuth, "%d") .. " deg", captionFont, p.muted)
  else
    text(x, l.y + 70, w, 20, satStatus(), captionFont, p.amber)
  end
end

local function settingsStatus()
  local d = settingsData
  if not d then return "Firmware has no GPS settings API" end
  return settingsNotice or (not d.connected and "Waiting for UBX GPS") or d.status or ""
end

local function drawColorSettings()
  local l, p = layout, palette
  text(l.x, l.y, l.w, 19, settingsStatus(), captionFont,
       settingsData and settingsData.fresh and p.teal or p.amber)
  local d = settingsData
  if not d then return end
  local y = l.y + 20
  local col1 = l.x + 7
  local col2 = l.x + math.floor(l.w * 0.49)
  local col3 = l.x + math.floor(l.w * 0.75)
  fill(l.x, y, l.w, 18, p.bar)
  text(col1, y, col2 - col1, 18, "Setting", captionFont, p.muted)
  text(col2, y, col3 - col2, 18, "Receiver", captionFont, p.muted)
  text(col3, y, l.x + l.w - col3, 18, "Request", captionFont, p.muted)
  local last = math.min(#settingsRows, firstSetting + settingsPerPage - 1)
  for i = firstSetting, last do
    local row = settingsRows[i]
    local key = row[1]
    local yy = y + 18 + (i - firstSetting) * l.settingsRow
    local selected = i == settingsRow
    fill(l.x, yy, l.w, l.settingsRow - 1, selected and p.tealPanel or p.panel)
    text(col1, yy, col2 - col1 - 3, l.settingsRow, row[2], smallFont, p.text)
    text(col2, yy, col3 - col2 - 3, l.settingsRow, settingText(key, appliedSetting(key)), smallFont, p.teal)
    local request = d.requested == key and d.requestedValue or nil
    text(col3, yy, l.x + l.w - col3 - 3, l.settingsRow, settingText(key, request), captionFont, p.muted)
    target(l.x, yy, l.w, l.settingsRow, "editRow", i)
  end
  local measured = d.observedIntervalMs and d.observedIntervalMs > 0 and
                   string.format("%.1f Hz", 1000 / d.observedIntervalMs) or "-"
  text(l.x, l.bottom - 34, l.w, 16,
       "Measured " .. measured .. "   Radio UART " .. (d.hostBaud or "-"), captionFont, p.muted)
  local profile = d.profileStatus or "Receiver RAM"
  local saved = d.savedBaud and ("  |  Saved " .. d.savedBaud) or ""
  text(l.x, l.bottom - 17, l.w, 16, profile .. saved, captionFont, p.muted)
end

local function drawColorEdit()
  local l, p = layout, palette
  touchTargets = {}
  local w = math.min(l.w - 10, 450)
  local h = 138
  local x, y = math.floor((width - w) / 2), math.floor((height - h) / 2)
  fill(x - 3, y - 3, w + 6, h + 6, p.bg)
  fill(x, y, w, h, p.alternate)
  fill(x, y, w, 2, p.teal)
  local row = settingsRows[settingsRow]
  text(x + 12, y + 8, w - 24, 25, row[2], valueFont, p.text)
  text(x + 12, y + 33, w - 24, 17,
       "Receiver  " .. settingText(row[1], appliedSetting(row[1])), captionFont, p.muted)
  local choices = row[3]
  local choiceW = math.floor((w - 24 - (#choices - 1) * 4) / #choices)
  for i, value in ipairs(choices) do
    button(x + 12 + (i - 1) * (choiceW + 4), y + 55, choiceW, 29,
           settingText(row[1], value), "choice", i, settingsChoice == i)
  end
  local actionW = math.floor((w - 32) / 2)
  button(x + 12, y + 95, actionW, 31, "Cancel", "cancel")
  button(x + w - 12 - actionW, y + 95, actionW, 31, "Apply", "apply", nil, true)
end

local monochromeDetails = false
local function drawMonochrome(data)
  local d = data or {}
  local y = 12
  lcd.clear()
  lcd.drawText(1, 1, page == 1 and "EdgeTX GPS" or pageNames[page], INVERS)
  lcd.drawText(width - 25, 1, page .. "/" .. #pageNames, smallFont)
  if page == 1 then
    lcd.drawText(1, y, data and (d.fix and "Fix reported" or "No fix reported") or "Internal GPS unavailable", smallFont)
    if monochromeDetails then
      lcd.drawText(1, y + 9, "Alt " .. display(d.alt, "%.1f m"), smallFont)
      lcd.drawText(1, y + 18, "Speed " .. display(d.speed, "%.1f m/s"), smallFont)
      lcd.drawText(1, y + 27, "Course " .. display(d.course, "%.1f deg"), smallFont)
    else
      lcd.drawText(1, y + 9, "Used " .. display(d.sats, "%d") .. "  HDOP " .. display(d.hdop, "%.2f"), smallFont)
      lcd.drawText(1, y + 18, "Lat " .. display(d.lat, "%.6f"), smallFont)
      lcd.drawText(1, y + 27, "Lon " .. display(d.lon, "%.6f"), smallFont)
    end
  elseif page == 2 then
    if #satellites == 0 then
      local status = not snapshot and "Waiting for NAV-SAT" or
                     (snapshot.fresh and "No satellites reported" or "NAV-SAT stale")
      lcd.drawText(1, y, status, smallFont)
    end
    for i = firstRow, math.min(#satellites, firstRow + rowsPerPage - 1) do
      local sat = satellites[i]
      lcd.drawText(1, y, satelliteName(sat, true), smallFont)
      lcd.drawText(math.floor(width * 0.35), y, sat.cn0 .. " dB-Hz", smallFont)
      lcd.drawText(math.floor(width * 0.75), y, sat.used and "Used" or "-", smallFont)
      y = y + 9
    end
  elseif page == 3 then
    local r = math.floor(math.min(width / 4, (height - 24) / 2))
    local cx, cy = r + 3, 12 + r
    lcd.drawRectangle(cx - r, cy - r, r * 2 + 1, r * 2 + 1)
    local points = plotPoints(cx, cy, r - 1)
    for _, point in ipairs(points) do
      if point.sat.used then lcd.drawFilledRectangle(point.x - 1, point.y - 1, 3, 3)
      else lcd.drawPoint(point.x, point.y) end
    end
    lcd.drawText(cx + r + 5, 14, #points .. " plotted", smallFont)
    lcd.drawText(cx + r + 5, 25, "Dot = used", smallFont)
  elseif settingsData then
    for i = firstSetting, math.min(#settingsRows, firstSetting + settingsPerPage - 1) do
      local row = settingsRows[i]
      local selected = i == settingsRow
      local v = editing and selected and row[3][settingsChoice] or appliedSetting(row[1])
      lcd.drawText(1, y, row[2], smallFont + (selected and INVERS or 0))
      lcd.drawText(math.floor(width * 0.60), y, settingText(row[1], v), smallFont)
      y = y + 9
    end
  else
    lcd.drawText(1, y, "Settings unavailable", smallFont)
  end
  local footer = logError and "CSV write error" or (filename and "ENT Stop CSV" or "ENT Log CSV")
  if page == 4 then
    local state = settingsStatus()
    footer = editing and "ENT Apply  EXIT Cancel" or
             (state ~= "" and state ~= "Receiver readback" and state or "ENT Edit")
  end
  lcd.drawText(1, height - 9, footer, smallFont)
end

local function selectPage(index)
  page, editing, nextSettingsRead = index, false, nil
  dragY = nil
  if index ~= 1 then firstOverviewTap, overviewTaps = nil, 0 end
end

local function scroll(step)
  if page == 2 then
    firstRow = clampRow(firstRow + step, #satellites, rowsPerPage)
  elseif page == 4 and not editing then
    settingsRow = math.max(1, math.min(#settingsRows, settingsRow + step))
    showSetting()
  end
end

local function touchAction(item, x, y, now)
  local action, value = item[5], item[6]
  if action == "page" then
    selectPage(value)
    if value == 1 then
      registerOverviewPress(now)
    end
  elseif action == "satellite" then selectedSv = value
  elseif action == "plot" then
    local limit = 14 * 14
    for _, point in ipairs(value) do
      local distance = (x - point.x) ^ 2 + (y - point.y) ^ 2
      if distance < limit then
        limit = distance
        selectedSv = satId(point.sat)
      end
    end
  elseif action == "editRow" then
    settingsRow = value
    handleSettings(EVT_VIRTUAL_ENTER)
  elseif action == "choice" then settingsChoice = value
  elseif action == "cancel" then editing = false
  elseif action == "apply" then handleSettings(EVT_VIRTUAL_ENTER)
  end
end

local function handleTouch(event, touch, now)
  if not colorDisplay or not touch or type(touch.x) ~= "number" or type(touch.y) ~= "number" then return end
  local x, y = touch.x, touch.y
  if event == EVT_TOUCH_FIRST then
    dragY = y
  elseif event == EVT_TOUCH_SLIDE and not editing and (page == 2 or page == 4) and
         (touch.startY or y) >= layout.y and (touch.startY or y) < layout.bottom then
    dragY = dragY or touch.startY or y
    local distance = dragY - y
    local step = distance >= 0 and math.floor(distance / 21) or math.ceil(distance / 21)
    if step ~= 0 then
      scroll(step)
      dragY = dragY - step * 21
    end
  elseif event == EVT_TOUCH_TAP then
    for i = #touchTargets, 1, -1 do
      local item = touchTargets[i]
      if x >= item[1] and x < item[1] + item[3] and y >= item[2] and y < item[2] + item[4] then
        if item[5] ~= "page" or item[6] ~= 1 then firstOverviewTap, overviewTaps = nil, 0 end
        touchAction(item, x, y, now)
        return
      end
    end
    firstOverviewTap, overviewTaps = nil, 0
  end
end

local function run(event, touch)
  if event == EVT_VIRTUAL_EXIT then
    if page == 4 and editing then editing = false else return 1 end
  end
  local now = getTime()
  local data = readGps()
  readSatellites(now)
  firstRow = clampRow(firstRow, #satellites, rowsPerPage)
  if page == 4 then readSettings(now) end
  if touch then
    handleTouch(event, touch, now)
  elseif event == EVT_VIRTUAL_NEXT_PAGE then
    selectPage(page % #pageNames + 1)
  elseif event == EVT_VIRTUAL_PREV_PAGE then
    selectPage((page - 2) % #pageNames + 1)
  elseif page == 4 then
    local old = settingsRow
    handleSettings(event)
    if settingsRow ~= old then showSetting() end
  elseif page == 1 and not colorDisplay and (event == EVT_VIRTUAL_NEXT or event == EVT_VIRTUAL_PREV) then
    monochromeDetails = not monochromeDetails
  elseif page == 2 and (event == EVT_VIRTUAL_NEXT or event == EVT_VIRTUAL_NEXT_REPT) then
    scroll(1)
  elseif page == 2 and (event == EVT_VIRTUAL_PREV or event == EVT_VIRTUAL_PREV_REPT) then
    scroll(-1)
  elseif event == EVT_VIRTUAL_ENTER then
    if not colorDisplay then
      toggleLog(now)
    elseif page == 1 then
      registerOverviewPress(now)
    end
  end

  if page == 4 then readSettings(now) end
  if filename and now >= nextLog then writeLog(now, data) end
  if colorDisplay then
    touchTargets = {}
    drawColorTabs()
    if page == 1 then drawColorOverview(data, now)
    elseif page == 2 then drawColorList()
    elseif page == 3 then drawColorSky()
    else drawColorSettings() end
    if page == 4 and editing then drawColorEdit() end
  else
    drawMonochrome(data)
  end
  return 0
end

return { run = run }
