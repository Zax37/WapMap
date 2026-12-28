-- The number of the ground is a sum. 192: floor, 0 to 48 its slope, 8 when that goes the other way.
-- A flat floor is the lower edge of its tile, so only a stripe is colored there.
-- 128: wall, 32 when it stops who goes right, 16 who goes left, 8 who jumps. 0 to 7 is the material.
local floorColors = { [0] = 0xFF00FF00, 0xFF60E0FF, 0xFFFFC000, 0xFFFF40C0, 0xFFA060FF, 0xFFFF6000, 0xFFC0FF80, 0xFFFF0000 }
local wallColor = 0xFF0000FF

local slopes = {
    [0] = { "Flat", 20, 20 },
    { "SlopeLower", 50, 0 },
    { "SlopeUpper", 100, 50 },
    { "Slope", 100, 0 },
}

local function material(number) return number > 0 and ", {EditObj_Lomax.Material} " .. number or "" end

local result = { { value = 0, label = "EditObj_Lomax.Empty", color = 0, left = 0, right = 0 } }

for number = 0, 7 do
    local right, left, up = number >= 4, number % 4 >= 2, number % 2 == 1
    local stops = {}
    if right then stops[#stops + 1] = "{EditObj_Lomax.StopsRight}" end
    if left then stops[#stops + 1] = "{EditObj_Lomax.StopsLeft}" end
    if up then stops[#stops + 1] = "{EditObj_Lomax.StopsUp}" end
    for kind = 0, 7 do
        result[#result + 1] = {
            value = 128 + number * 8 + kind, color = wallColor, left = 100, right = 100,
            label = "{EditObj_Lomax.Wall}" .. (#stops > 0 and ": " .. table.concat(stops, ", ") or "") .. material(kind),
        }
    end
end

for slope = 0, 3 do
    for other = 0, 1 do
        local name, left, right = slopes[slope][1], slopes[slope][2], slopes[slope][3]
        for kind = 0, 7 do
            result[#result + 1] = {
                value = 192 + slope * 16 + other * 8 + kind, color = floorColors[kind],
                left = other == 1 and right or left, right = other == 1 and left or right,
                label = "{EditObj_Lomax." .. name .. "}" .. (slope > 0 and (other == 1 and " /" or " \\") or "") ..
                    material(kind),
            }
        end
    end
end

return result
