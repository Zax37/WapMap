-- The number of a tile, or of a part of it, is a sum.
local solid, climb, oneWay = 2, 4, 64

local function kind(value, label, color)
    return { value = value, label = label, color = color, left = 100, right = 100 }
end

local text = function(key) return "EditObj_MicroMan." .. key end

return {
    { value = 0, label = text("Empty"), color = 0, left = 0, right = 0 },
    kind(solid, text("Solid"), 0xFF0000FF),
    kind(climb, text("Climb"), 0xFFFFFF00),
    kind(solid + climb, "{EditObj_MicroMan.Solid}, {EditObj_MicroMan.Climb}", 0xFFFF8000),
    kind(solid + oneWay, text("OneWay"), 0xFF00FF00),
    kind(solid + climb + oneWay, "{EditObj_MicroMan.OneWay}, {EditObj_MicroMan.Climb}", 0xFFFF40C0),
}
