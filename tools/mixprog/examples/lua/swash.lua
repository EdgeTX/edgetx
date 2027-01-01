-- The same function as swash120.mix. A Lua script can only have 6 inputs, so
-- the weights are constants.
local W_ELE, W_AIL, W_COL = 1, 1, 1
local SIN60 = 0.8660254
-- a trim as a source is 100% where the trim of a stick is 250 of 1024
local TRIM = 0.25

local inputs = {
  { "ele", SOURCE },
  { "eleTrm", SOURCE },
  { "ail", SOURCE },
  { "ailTrm", SOURCE },
  { "col", SOURCE },
  { "ring", VALUE, 1, 100, 100 },
}
local outputs = { "cyc1", "cyc2", "cyc3" }

local sqrt = math.sqrt

local function run(ele, eleTrim, ail, ailTrim, col, ring)
  ring = ring * 10.24
  local r = sqrt(ele * ele + ail * ail)
  if r > ring then
    ele = ele * ring / r
    ail = ail * ring / r
  end
  ele = (ele + eleTrim * TRIM) * W_ELE
  ail = (ail + ailTrim * TRIM) * W_AIL * SIN60
  col = col * W_COL
  local back = col + ele * 0.5
  return col - ele, back + ail, back - ail
end

return { input = inputs, output = outputs, run = run }
