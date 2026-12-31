-- Selecting for the editor: says what stands in a place, and draws it anew in another one. `find(map, x, y)` knows what things there
-- are and returns nil or a table:
--
--     brush = { name =, name_PL = }, x1, y1, x2, y2: its name and place
--     sides = "lrtb", moves = "xy": which sides can be dragged and in which directions all of it can be moved
--     edge = true: it's only an edge of something bigger
--     adapts = true: it can have another size in another place
--     check(): returns false when moving it has spoiled something else, if there's such a function
--     remove(): takes it away, if that's possible
--     place(left, top, right, bottom): takes it away and draws it there; returns one of its tiles, and its left and top when they
--         differ from what was asked for, or nothing when there's no room
--
-- tools.open(plane) returns a map from map.lua, tools.close(map, isRight) finishes everything around and puts it on the real map if
-- isRight() returns true then, and tools.attach(found), which may be missing, returns a function that moves objects to the new thing,
-- or deletes them when it's called without one.
return function(tools, find)
    local function describe(map, x, y)
        local found = find(map, x, y)
        if not found then return end
        local brush = found.brush or {}
        return found.x1, found.y1, found.x2, found.y2, found.sides, found.moves,
            wmGetLangCode() == "PL" and brush.name_PL or brush.name or "", found.edge or false, x, y
    end

    local result = {}
    -- What stands in this place: x1, y1, x2, y2, sides that can be dragged ("l", "r", "t", "b"), directions in which all of it can
    -- be moved ("x", "y"), its name, true if it's only an edge, and one of its tiles.
    function result.pick(plane, x, y) return describe(tools.open(plane), x, y) end
    -- Draws the structure from this place anew in another one, or removes it when there's no other. Returns what pick would for the
    -- new one. Returns nothing and leaves the map as it is when there's no room.
    function result.reshape(plane, x, y, x1, y1, x2, y2)
        local map = tools.open(plane)
        local found = find(map, x, y)
        if not found then return end
        local moveObjects = tools.attach and tools.attach(found) or function() end
        if not x1 then
            if found.remove then
                found.remove()
                moveObjects()
                tools.close(map)
            end
            return
        end
        local newX, newY, left, top = found.place(x1, y1, x2, y2)
        if not newX then return end
        left, top = left or x1, top or y1
        local width, height = found.x2 - found.x1, found.y2 - found.y1
        local isMoved, isDone = x2 - x1 == width and y2 - y1 == height, false
        tools.close(map, function()
            -- Something else could have come out of it, when there's no floor under a column for example.
            local new = find(map, newX, newY)
            isDone = new and new.brush == found.brush and new.edge == found.edge and not (found.check and not found.check())
            if isDone and isMoved and not new.edge and not new.adapts then
                isDone = new.x1 == left and new.y1 == top and new.x2 == left + width and new.y2 == top + height
            end
            if isDone then moveObjects(new) end
            return isDone
        end)
        if isDone then return describe(map, newX, newY) end
    end
    return result
end
