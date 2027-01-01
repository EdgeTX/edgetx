-- The same function as slew.mix. The rate is in percent per second.
local inputs = {
  { "src", SOURCE },
  { "rate", VALUE, 1, 1000, 100 },
}
local outputs = { "value" }

local min, max, getTime = math.min, math.max, getTime
local value, last

local function run(src, rate)
  local now = getTime()
  if value then
    local step = rate * 10.24 * (now - last) * 0.01
    value = value + max(-step, min(step, src - value))
  else
    value = src
  end
  last = now
  return value
end

return { input = inputs, output = outputs, run = run }
