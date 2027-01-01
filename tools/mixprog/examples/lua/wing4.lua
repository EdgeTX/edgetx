-- The same function as wing4.mix. A Lua script can only have 6 inputs, so the
-- two parameters for the brake are constants.
local BRAKE_AIL, BRAKE_FLAP = 0.3, -0.8

local inputs = {
  { "ail", SOURCE },
  { "flap", SOURCE },
  { "brake", SOURCE },
  { "diff", VALUE, 0, 100, 40 },
  { "flpAil", VALUE, -100, 100, 50 },
  { "ailFlp", VALUE, -100, 100, 25 },
}
local outputs = { "ail_l", "ail_r", "flap_l", "flap_r" }

local min = math.min

local function run(ail, flap, brake, diff, flapAil, ailFlap)
  diff = diff * 0.01
  local left = ail - min(ail, 0) * diff
  local right = -ail - min(-ail, 0) * diff
  local camber = flap * flapAil * 0.01 + brake * BRAKE_AIL
  local flaps = brake * BRAKE_FLAP + flap
  local roll = ail * ailFlap * 0.01
  return left + camber, right + camber, flaps + roll, flaps - roll
end

return { input = inputs, output = outputs, run = run }
