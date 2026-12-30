-- The way of a cloud or an UFO: up to twelve tiles in the rectangles of the object, two in each, up to the first empty one.
local rects = { "moveRect", "hitRect", "attackRect", "clipRect", "userRect1", "userRect2" }
local path = { rects = rects, most = 2 * #rects }

function path.read(obj)
    local places = {}
    for _, name in ipairs(rects) do
        local r = obj[name]
        for _, place in ipairs({ { r.x1, r.y1 }, { r.x2, r.y2 } }) do
            if place[1] == 0 and place[2] == 0 then return places end
            places[#places + 1] = place
        end
    end
    return places
end

function path.write(obj, places)
    for i, name in ipairs(rects) do
        local first, second = places[2 * i - 1] or { 0, 0 }, places[2 * i] or { 0, 0 }
        obj[name] = { x1 = first[1], y1 = first[2], x2 = second[1], y2 = second[2] }
    end
end

return path
