-- Things that move or go off by themselves. The meaning of parameters comes from the code and maps of the game.
local fields = include("fields")
local path = include("path")
local text, window = fields.text, fields.window

local rollingBall = window("RollingBall", { "imageSet", "speed" }, function()
    return { fields.direction("LEVEL_ROLLINGBALL"), fields.time("speed", "StepTime", "TimeHint") }
end, { moved = function() end })

local hazard = window("Hazard", { "points", "damage" }, function()
    return { fields.time("points", "Delay"), fields.time("damage", "RestTime") }
end)

-- The points can be dragged on the map; they're always in the middle of a tile.
local function readPlaces(obj, v)
    v.places = path.read(obj)
    for i, place in ipairs(v.places) do v["place" .. i] = fields.middle(place[1], place[2]) end
end

local function moving(title, params, layout)
    return window(title, params, function(obj, v, ctx)
        local result = layout(obj, v, ctx)
        result[#result + 1] = { kind = "label", label = text(#v.places > 0 and "PathInfo" or "PathEmpty") }
        result[#result + 1] = {
            kind = "button", id = "addPlace", label = text("AddPlace"), enabled = #v.places < path.most
        }
        result[#result + 1] = {
            kind = "button", id = "removePlace", label = text("RemovePlace"), enabled = #v.places > 0, sameRow = true
        }
        for i = 1, #v.places do result[#result + 1] = { kind = "handle", id = "place" .. i } end
        return result
    end, {
        open = readPlaces,
        changed = function(obj, v, ctx, field)
            local number = tonumber(field:match("^place(%d+)$"))
            if field == "addPlace" then
                local column, row = fields.tileOf(obj.x, obj.y)
                local last = v.places[#v.places] or { column, row }
                v.places[#v.places + 1] = { last[1] + 2, last[2] }
            elseif field == "removePlace" then
                v.places[#v.places] = nil
            elseif number then
                local column, row = fields.tileOf(v[field][1], v[field][2])
                -- The first tile of the map would end the path.
                v.places[number] = { math.max(column, 0), math.max(row, column <= 0 and 1 or 0) }
            else
                return
            end
            path.write(obj, v.places)
            readPlaces(obj, v)
        end,
    })
end

local function common()
    return { fields.time("speed", "MoveTime", "TimeHint"), fields.time("damage", "PathPause") }
end
local pathHazard = moving("PathHazard", { "speed", "damage" }, common)
local ufo = moving("Ufo", { "speed", "damage", "faceDir" }, function()
    local result = common()
    result[3] = fields.time("faceDir", "LightTime", "TimeHint")
    return result
end)

local clockwise, counterClockwise = text("Clockwise"), text("CounterClockwise")

local slime = window("Slime", { "imageSet", "direction", "speed" }, function(obj, v)
    return {
        fields.place(obj, "corner", "Corner", "speedX", "speedY"),
        fields.direction("LEVEL_KITCHENSLIME"),
        fields.choice("direction", "Turns", {
            { value = 0, label = clockwise }, { value = 1, label = counterClockwise }
        }, v.original.direction),
        fields.time("speed", "MoveTime", "TimeHint"),
    }
end, { places = { corner = { "speedX", "speedY" } } })

local dropper = window("Dropper", { "imageSet", "speed" }, function()
    return { fields.direction("LEVEL_OBJECTDROPPER"), fields.time("speed", "MoveTime", "TimeHint") }
end)

local spotLight = window("SpotLight", { "smarts", "damage", "direction", "points" }, function(obj, v)
    return {
        fields.number("smarts", "Radius", 99),
        fields.time("damage", "LightTime", "TimeHint"),
        fields.choice("direction", "Turns", {
            { value = 0, label = counterClockwise }, { value = 1, label = clockwise }
        }, v.original.direction),
        fields.choice("points", "Start", {
            { value = 0, label = text("StartUsual") }, { value = 1, label = text("StartOpposite") }
        }, v.original.points),
    }
end)

return {
    rollingBall = rollingBall, hazard = hazard, pathHazard = pathHazard, ufo = ufo, slime = slime, dropper = dropper,
    spotLight = spotLight,
}
