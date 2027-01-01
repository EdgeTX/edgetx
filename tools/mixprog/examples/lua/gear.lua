-- The same function as gear_doors.mix. Times are in 0.1 s.
local inputs = {
  { "down", SOURCE },
  { "t_door", VALUE, 1, 100, 10 },
  { "t_gear", VALUE, 1, 100, 20 },
}
local outputs = { "doors", "gear" }

local min, max, getTime = math.min, math.max, getTime
local pos, last

local function run(down, tDoor, tGear)
  local now = getTime()
  tDoor = tDoor * 0.1
  tGear = tGear * 0.1
  local length = 2 * tDoor + tGear
  local target = down > 0 and length or 0
  if pos then
    local dt = (now - last) * 0.01
    pos = pos + max(-dt, min(dt, target - pos))
  else
    pos = target
  end
  last = now

  local doors = min(min(length - pos, pos) / tDoor, 1)
  local gear = min(max((pos - tDoor) / tGear, 0), 1)
  return doors * 2048 - 1024, gear * 2048 - 1024
end

return { input = inputs, output = outputs, run = run }
