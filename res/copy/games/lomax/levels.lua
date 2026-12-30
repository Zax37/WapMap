-- How the game puts rooms of a map together, which the maps don't tell: a level has a few parts, one after another, and a
-- part is a few rooms seen at the same time, the nearest one first. In "deep" levels the hero can go to all rooms of a part
-- but the last one, which is only the background; in others only the first room isn't a background.
local levels = {
    { map = "MEDIEVAL", parts = { { 0, 11, 12, 13 }, { 1, 11, 12, 13 }, { 2, 11, 12, 13 } } },
    { map = "MEDIEVAL", parts = { { 3, 14, 15, 16 }, { 4, 14, 15, 16 }, { 5, 14, 15, 16 } } },
    { map = "VILLAGE", deep = true, parts = { { 0, 1, 13, 14 }, { 2, 3, 4, 5, 6, 7, 8, 9, 10, 13, 14 } } },
    { map = "MEDIEVAL", parts = { { 6, 11, 12, 13 }, { 7, 11, 12, 13 }, { 8, 14, 15, 16 } } },
    { map = "VILLAGE", deep = true, parts = { { 11, 12, 13, 14 } } },
    { map = "MEDIEVAL", parts = { { 9, 11, 12, 13 }, { 10, 15, 16 } } },
    { map = "HAUNTED", parts = { { 0, 25, 26, 27 }, { 1, 25, 26, 27 } } },
    { map = "HAUNTED", parts = { { 2, 28 }, { 3, 28 } } },
    { map = "HAUNTED", deep = true, parts = { { 4, 5, 6, 19, 27 } } },
    { map = "HAUNTED", parts = { { 7, 25, 26, 27 }, { 8, 25, 26, 27 } } },
    { map = "HAUNTED", deep = true, parts = { { 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 27 } } },
    { map = "HAUNTED", parts = { { 20, 21, 25, 26, 27 }, { 22, 25, 26, 27 } } },
    { map = "HAUNTED", parts = { { 23, 28 }, { 24, 28 } } },
    { map = "WEST", parts = { { 0, 12, 13 }, { 1, 12, 13 } } },
    { map = "WEST", deep = true, parts = { { 2, 3, 4, 13 } } },
    { map = "WEST", parts = { { 5, 12, 13 }, { 6, 12, 13 } } },
    { map = "WEST", deep = true, parts = { { 7, 8, 9, 13 } } },
    { map = "WEST", parts = { { 10, 12, 13 }, { 11, 12, 13 } } },
    { map = "ED", parts = { { 0, 14, 15 }, { 1, 14, 15 } } },
    { map = "ED", deep = true, parts = { { 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 14, 15 } } },
    { map = "ED", parts = { { 12, 14, 15 }, { 13, 14, 15 } } },
    { map = "BONUS", parts = { { 0, 5 }, { 1, 5 }, { 2, 5 }, { 3, 5 }, { 4, 5 } } },
    { map = "MAP", parts = { { 0 } } },
    { map = "TITLE", parts = { { 4 }, { 0, 1, 2, 3 } } },
}

local M = {}

-- Where the room is: { level, part, index, rooms, deep }, all counted from 1. A room that is the background of many parts
-- belongs to the first of them. Nothing for rooms that the game doesn't use.
function M.find(map, room)
    for number, level in ipairs(levels) do
        if level.map == map then
            for part, rooms in ipairs(level.parts) do
                for index, entry in ipairs(rooms) do
                    if entry == room then
                        return {
                            level = number, part = part, parts = level.parts, index = index, rooms = rooms,
                            deep = level.deep and #rooms > 1 or false
                        }
                    end
                end
            end
        end
    end
end

-- Whether the hero can be there.
function M.isPlayed(place) return place.index == 1 or place.deep and place.index < #place.rooms end

-- The room whose palettes are used.
function M.colorsOf(map, room)
    local place = M.find(map, room)
    return place and place.rooms[1] or room
end

function M.nextPart(place)
    local rooms = place.parts[place.part + 1]
    return rooms and rooms[1]
end

-- The room this many steps further from the screen.
function M.behind(place, steps)
    local index = place.index + steps
    if index < 1 or not place.deep or index >= #place.rooms then return end
    return place.rooms[index]
end

return M
