-- Bridges lead to the room behind, so the game shows them in perspective: a floor made of straight parts, some with
-- railings at both sides.
return function(assets)

local distance = 180 -- between the rooms
local thickness = 4 -- of the floor without railings, and of the railings

-- Points of the floor from the nearest one: how far and how high they are.
local kinds = {
    Bridge = {
        width = 52, railing = 24, ends = true, points = { { 10, -2 }, { 60, -22 }, { 110, -22 }, { 160, -2 } },
        images = { floor = 7, below = 8, left = 3, right = 4, top = 5 },
    },
    Hangover = {
        width = 52, railing = 24, ends = true, points = { { 10, 0 }, { 60, 10 }, { 110, 10 }, { 160, 0 } },
        images = { floor = 1, below = 1, left = 2, right = 2, top = 3 },
    },
    Bret = {
        width = 48, points = { { 10, -9 }, { 160, 1 } }, images = { floor = 1, below = 1, front = 2, left = 3, right = 4 },
    },
}

local function corner(x, y, point) return { x = x, y = point[2] + y, depth = point[1] / distance } end

-- What is drawn between the rooms, the furthest things first. Those turned away from the view aren't seen.
return function(obj, ctx)
    local kind = kinds[obj.logic]
    local set = kind and assets.surfaces(obj.logic)
    if not kind or not ctx.hasImageSet(set) then return end
    local result, images = {}, kind.images
    local function add(image, a, b, c, d) result[#result + 1] = { imageSet = set, frame = image, corners = { a, b, c, d } } end

    if kind.ends then result[1] = { imageSet = assets.imageSet(obj.logic), frame = 1, x = 0, y = 2, depth = 1 } end

    local side = kind.width / 2
    -- A side of something, from height a to b, as it's seen from the left and from the right.
    local function wall(x, a, b, near, far)
        add(images.left, corner(x, a, far), corner(x, a, near), corner(x, b, near), corner(x, b, far))
        add(images.right, corner(x, a, near), corner(x, a, far), corner(x, b, far), corner(x, b, near))
    end
    for i = #kind.points - 1, 1, -1 do
        local near, far = kind.points[i], kind.points[i + 1]
        local low = kind.railing and 0 or thickness
        add(images.below, corner(side, low, far), corner(-side, low, far), corner(-side, low, near), corner(side, low, near))
        add(images.floor, corner(-side, 0, far), corner(side, 0, far), corner(side, 0, near), corner(-side, 0, near))
        if kind.railing then
            local inside, top = side - thickness, -kind.railing
            for _, x in ipairs({ -side, inside }) do
                wall(x, top, 0, near, far)
                wall(x + thickness, top, 0, near, far)
                add(images.top, corner(x, top, far), corner(x + thickness, top, far), corner(x + thickness, top, near), corner(x, top, near))
            end
        else
            wall(-side, 0, thickness, near, far)
            wall(side, 0, thickness, near, far)
        end
    end
    if images.front then
        local near = kind.points[1]
        add(images.front, corner(-side, 0, near), corner(side, 0, near), corner(side, thickness, near), corner(-side, thickness, near))
    end
    return result
end

end
