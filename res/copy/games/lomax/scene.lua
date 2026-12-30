-- What is seen behind a room, and rooms where whoever leaves at one side comes back at the other.
local flags = include("flags")
local levels = include("levels")

local screenWidth, screenHeight = 320, 240
local belowTop, belowTopWhenDeep = 16, 32 -- the camera doesn't show the first rows
local nextScale = 0.749 -- of the room right behind the hero's one
local farX, farY = 160, 80 -- where things get closer to with the distance

-- How a room follows the camera is told by an object in it. There can be one for a certain part of a level.
local function findPace(objects, place)
    local own = 10 * place.level + place.part
    local common
    for _, obj in ipairs(objects) do
        if obj.logic:lower() == "scrollmap" then
            if not flags.has(obj.smarts, flags.special) then common = common or obj
            elseif obj.user7 == own then return obj end
        end
    end
    return common
end

return function(map)
    local place = levels.find(map.room.map, map.room.number)
    if not place or not levels.isPlayed(place) then return end

    local scene = {
        width = screenWidth, height = screenHeight, top = place.deep and belowTopWhenDeep or belowTop,
        centerX = farX, centerY = farY, layers = {},
    }
    for _, obj in ipairs(map.objects(map.room.number)) do
        if obj.logic == "ForceScrolling" then scene.loopX = true end
    end

    local first = place.index + 1
    for index = first, #place.rooms do
        local isBackground = not place.deep or index == #place.rooms
        if isBackground or index == first then
            local layer = { room = place.rooms[index], scale = isBackground and 1 or nextScale, paceX = 0, paceY = 0 }
            local pace = findPace(map.objects(layer.room), place)
            if pace then
                layer.paceX, layer.paceY = pace.user2 / 100, pace.user4 / 100
                layer.x, layer.y = pace.user5, pace.user6
            end
            scene.layers[#scene.layers + 1] = layer
        end
    end
    -- The hero can go back to it.
    local before = levels.behind(place, -1)
    if before then scene.front = { room = before, scale = nextScale } end
    return scene
end
