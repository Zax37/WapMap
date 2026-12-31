-- Selecting for the editor: says what stands in a place, and draws it anew in another one. `find(map, x, y, level)` knows what things
-- there are and returns nil or a table:
--
--     brush = { name =, name_PL = }, x1, y1, x2, y2: its name and place
--     family = anything: the same for things that can become each other when they are stretched
--     sides = "lrtb", moves = "xy": which sides can be dragged and in which directions all of it can be moved
--     edge = true: it's only an edge of something bigger
--     adapts = true: it can have another size in another place
--     level = 1: which of the things that are in the same place it is, when `find` knows more than one, see below
--     check(): returns false when moving it has spoiled something else, if there's such a function
--     remove(): takes it away, if that's possible
--     place(left, top, right, bottom): takes it away and draws it there; returns one of its tiles, and its left and top when they
--         differ from what was asked for, or nothing when there's no room; missing when it can't be moved or stretched
--
-- When something is behind something else, `level` says which one is meant: 0 is the first one, and after the last one comes the first
-- one again. The editor asks for the next one when someone clicks what is already selected.
--
-- tools.open(plane) returns a map from map.lua, tools.close(map, isRight) finishes everything around and puts it on the real map if
-- isRight() returns true then. tools.attach(found, map), which may be missing, returns a function that moves objects to the new
-- thing, or deletes them when it's called without one. tools.prepare(map, found) may draw what is around in another way before it
-- changes, and returns true when it did.
local MOST = 8 -- things in one place

return function(tools, find)
    local function describe(found, x, y)
        if not found then return end
        local brush = found.brush or {}
        return found.x1, found.y1, found.x2, found.y2, found.sides, found.moves,
            wmGetLangCode() == "PL" and brush.name_PL or brush.name or "", found.edge or false, x, y, found.level or 0
    end

    -- A map for changing the thing in this place, and the thing.
    local function open(plane, x, y, level)
        local map = tools.open(plane)
        local found = find(map, x, y, level)
        local other = found and tools.prepare and tools.open(plane)
        if other and tools.prepare(other, found) then
            local new = find(other, x, y, level)
            if new and new.edge == found.edge and new.x1 == found.x1 and new.y1 == found.y1 and new.x2 == found.x2 and new.y2 == found.y2 then
                return other, new
            end
        end
        return map, found
    end

    local result = {}
    -- What stands in this place: x1, y1, x2, y2, sides that can be dragged ("l", "r", "t", "b"), directions in which all of it can
    -- be moved ("x", "y"), its name, true if it's only an edge, one of its tiles, and its level.
    function result.pick(plane, x, y, level) return describe(find(tools.open(plane), x, y, level or 0), x, y) end
    -- Draws the structure from this place anew in another one, or removes it when there's no other. Returns what pick would for the
    -- new one. Returns nothing and leaves the map as it is when there's no room.
    function result.reshape(plane, x, y, x1, y1, x2, y2, level)
        local map, found = open(plane, x, y, level or 0)
        if not found then return end
        if x1 == found.x1 and y1 == found.y1 and x2 == found.x2 and y2 == found.y2 then return describe(found, x, y) end
        local moveObjects = tools.attach and tools.attach(found, map) or function() end
        if not x1 then
            if found.remove then
                found.remove()
                moveObjects()
                tools.close(map)
            end
            return
        end
        if not found.place then return end -- it can only be removed
        local newX, newY, left, top = found.place(x1, y1, x2, y2)
        if not newX then return end
        left, top = left or x1, top or y1
        local width, height = found.x2 - found.x1, found.y2 - found.y1
        local isMoved = x2 - x1 == width and y2 - y1 == height
        -- Is it the same thing? Something else could have come out of it, when there's no floor under a column for example.
        local function isSame(new)
            if (new.family or new.brush) ~= (found.family or found.brush) or new.edge ~= found.edge then return false end
            if not isMoved or new.edge or new.adapts then return true end
            return new.x1 == left and new.y1 == top and new.x2 == left + width and new.y2 == top + height
        end
        local new
        tools.close(map, function()
            for other = 0, MOST do
                new = find(map, newX, newY, other)
                if not new or (new.level or 0) ~= other then
                    new = nil
                    return false
                end
                if isSame(new) then break end
                new = nil
            end
            if not new or found.check and not found.check() then
                new = nil
                return false
            end
            moveObjects(new)
            return true
        end)
        return describe(new, newX, newY)
    end
    return result
end
