-- The number of a tile, or of a part of it, is a sum.
local solid, climb, oneWay = 2, 4, 64

local text = function(key) return "EditObj_MicroMan." .. key end

local function kind(value, name, color)
    return { value = value, label = text(name), hint = text(name .. "Hint"), color = color, left = 100, right = 100 }
end

return {
    { value = 0, label = text("Empty"), color = 0, left = 0, right = 0 },
    kind(solid, "Solid", 0xFF0000FF),
    kind(climb, "Climb", 0xFFFFFF00),
    kind(solid + climb, "SolidClimb", 0xFFFF8000),
    kind(solid + oneWay, "OneWay", 0xFF00FF00),
    kind(solid + climb + oneWay, "OneWayClimb", 0xFFFF40C0),
}
