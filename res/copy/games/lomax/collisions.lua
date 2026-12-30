-- The number of the ground is a sum, read here the way the game does. 192: floor, 0 to 48 its slope, 8 when that goes the other
-- way, and 0 to 7 what happens to who runs on it. A flat floor is the lower edge of its tile, so only a stripe is colored there.
-- 128: wall, 32 when it stops who goes right, 16 who goes left, 8 who jumps; it doesn't matter what the rest is.
local text = function(key) return "EditObj_Lomax." .. key end
local function named(key) return "{EditObj_Lomax." .. key .. "}" end

local sideColor, ceilingColor, nothingColor = 0xFF0000FF, 0xFFA060FF, 0xFF202020

local slopes = {
    [0] = { "Flat", 20, 20 },
    { "SlopeLower", 50, 0 },
    { "SlopeUpper", 100, 50 },
    { "Slope", 100, 0 },
}
-- The first three are all that the game tells apart. The others work like the second one.
local surfaces = { [0] = { "SurfaceDust", 0xFF00FF00 }, { "SurfacePlain", 0xFF60E0FF }, { "SurfaceCoins", 0xFFFFC000 } }

local result = { { value = 0, label = text("Empty"), color = 0, left = 0, right = 0 } }

for kind = 0, 7 do
    local surface = surfaces[kind] or surfaces[1]
    for slope = 0, 3 do
        for other = 0, slope > 0 and 1 or 0 do
            local name, left, right = slopes[slope][1], slopes[slope][2], slopes[slope][3]
            result[#result + 1] = {
                value = 192 + slope * 16 + other * 8 + kind, color = surface[2], offered = kind < 3,
                left = other == 1 and right or left, right = other == 1 and left or right,
                label = named(name) .. (slope > 0 and (other == 1 and " /" or " \\") or "") .. ", " .. named(surface[1] .. "Short"),
                group = text(surface[1]), hint = text(name .. "Hint"),
            }
        end
        -- A flat floor has no other way.
        if slope == 0 then
            result[#result + 1] = {
                value = 200 + kind, color = surface[2], offered = false, left = 20, right = 20,
                label = named("Flat") .. ", " .. named(surface[1] .. "Short"), group = text(surface[1]), hint = text("FlatHint"),
            }
        end
    end
end

for _, number in ipairs({ 6, 4, 2, 7, 5, 3, 1, 0 }) do
    local right, left, up = number >= 4, number % 4 >= 2, number % 2 == 1
    local stops = {}
    if right then stops[#stops + 1] = named("StopsRight") end
    if left then stops[#stops + 1] = named("StopsLeft") end
    if up then stops[#stops + 1] = named("StopsUp") end
    local sides = right or left
    for kind = 0, 7 do
        result[#result + 1] = {
            value = 128 + number * 8 + kind, offered = kind == 0 and number > 0,
            color = sides and sideColor or up and ceilingColor or nothingColor,
            left = #stops > 0 and 100 or 20, right = #stops > 0 and 100 or 20,
            label = named(sides and "Wall" or up and "Ceiling" or "NoWall") .. (sides and ": " .. table.concat(stops, ", ") or ""),
            group = text(sides and "Wall" or up and "Ceiling" or "NoWall"),
        }
    end
end

return result
