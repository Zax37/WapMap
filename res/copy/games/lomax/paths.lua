-- Where platforms go, like ../claw/drawingElevators.lua: a selected one is also drawn at the ends of its way. The numbers of its
-- kind are explained in kinds.lua. Source: the code of the game, and whole numbers are rounded like there.
return function(assets)

local flags = include("flags")

local ghost, trace = 0x77FFFFFF, 0xAAFFFFFF
local circle = 1024 -- angles are parts of a circle, counterclockwise from the bottom
local fine = 16 -- the parts of one that swings are divided further
local ropes = "LIFT" -- a platform with two ropes, drawn from the place they hang on
local screenHeight = 240
local arrowLength = 40 -- shorter ones are drawn without a shaft

local function towardsZero(n) return n < 0 and math.ceil(n) or math.floor(n) end

local function wave(angle, size) return towardsZero(math.sin(angle * 2 * math.pi / circle) * size) end
local function coWave(angle, size) return towardsZero(math.cos(angle * 2 * math.pi / circle) * size) end

local function image(x, y, imageSet, angle)
    return { kind = "image", x1 = x, y1 = y, imageSet = imageSet, angle = angle and -angle * 360 / circle, color = ghost }
end

local function arrow(x1, y1, x2, y2, twoHeaded)
    return { kind = "arrow", x1 = x1, y1 = y1, x2 = x2, y2 = y2, color = ghost, twoHeaded = twoHeaded }
end

-- "place" gives a point for each number.
local function addLine(result, from, to, pieces, place)
    local lastX, lastY = place(from)
    for i = 1, pieces do
        local x, y = place(from + (to - from) * i / pieces)
        if x ~= lastX or y ~= lastY then
            result[#result + 1] = { kind = "line", x1 = lastX, y1 = lastY, x2 = x, y2 = y, color = trace }
        end
        lastX, lastY = x, y
    end
end

local function motionSet(obj, ctx, motion)
    local set = assets.motionSet(obj.logic, motion)
    return ctx.hasImageSet(set) and set or nil
end

-- To and fro on both axes, starting from the middle of each.
local function addToAndFro(result, obj, rangeX, rangeY, speedX, speedY)
    local function speed(value, range)
        value = (value + circle / 2) % circle - circle / 2
        return range == 0 and 0 or value
    end
    speedX, speedY = speed(speedX, rangeX), speed(speedY, rangeY)
    if speedX == 0 and speedY == 0 then return end
    local a, b = math.abs(speedX), math.abs(speedY)
    while b > 0 do a, b = b, a % b end
    local timesX, timesY = speedX / a, speedY / a
    local function place(at)
        return obj.x + wave(at * timesX, rangeX / 2), obj.y + wave(at * timesY, rangeY / 2)
    end

    if speedX == 0 or speedY == 0 or math.abs(speedX) == math.abs(speedY) then
        local x1, y1 = place(circle / 4 / (speedX ~= 0 and timesX or timesY))
        local x2, y2 = 2 * obj.x - x1, 2 * obj.y - y1
        result[#result + 1] = image(x1, y1)
        result[#result + 1] = image(x2, y2)
        result[#result + 1] = arrow(x1, y1, x2, y2, true)
        return
    end
    local turns = math.max(math.abs(timesX), math.abs(timesY))
    local mostTurns, mostImages = 8, 12
    if turns > mostTurns then -- it gets nearly everywhere
        local x, y = math.floor(math.abs(rangeX) / 2), math.floor(math.abs(rangeY) / 2)
        result[#result + 1] = {
            kind = "area", x1 = obj.x - x, y1 = obj.y - y, x2 = obj.x + x, y2 = obj.y + y, color = trace, fill = false
        }
        return
    end
    addLine(result, 0, circle, 32 * turns, place)
    local seen, count = {}, 0
    for _, times in ipairs({ math.abs(timesX), math.abs(timesY) }) do
        for i = 1, 2 * times do
            local x, y = place((i - 0.5) * circle / 2 / times)
            local key = x .. "," .. y
            if not seen[key] and count < mostImages then
                seen[key], count = true, count + 1
                result[#result + 1] = image(x, y)
            end
        end
    end
end

local function mega(result, obj, ctx)
    local chain = obj.user5
    local link = chain > 0 and motionSet(obj, ctx, "PART")
    if link then -- the chain hangs down to the edge of the screen
        for y = 0, screenHeight, math.max(chain, 4) do result[#result + 1] = image(obj.x, obj.y + y, link) end
    end

    local waitsForHero, sinks = 2, 4
    if flags.has(obj.smarts, sinks) then -- as long as the hero stands on it; the speed is in 1/100 of a pixel
        local speed = obj.user4
        if speed == 0 then return end
        local returns = speed > 0 and flags.has(obj.smarts, waitsForHero)
        result[#result + 1] = arrow(obj.x, obj.y, obj.x, obj.y + (speed > 0 and 1 or -1) * screenHeight / 2, returns)
        return
    end
    addToAndFro(result, obj, obj.user1, obj.user2, obj.user3, obj.user4)
end

local function maja(result, obj)
    addToAndFro(result, obj, obj.user1, obj.user2, obj.user3, obj.user4)
end

local function rotator(result, obj, ctx)
    local length, platforms, speed, first = obj.user1, obj.user2, obj.user3, math.floor((obj.user4 + 7) / fine)
    local staysLevel, mostPlatforms = 1, 32
    platforms = math.min(platforms, mostPlatforms)
    if platforms <= 0 then return end
    local function place(angle) return obj.x + wave(angle, length), obj.y + coWave(angle, length) end
    addLine(result, 0, circle, 48, place)

    local set = motionSet(obj, ctx, flags.has(obj.smarts, staysLevel) and ropes or "TREE")
    local step = math.floor(circle / platforms)
    for i = 0, platforms - 1 do
        local x, y = place(first + i * step)
        result[#result + 1] = { kind = "line", x1 = obj.x, y1 = obj.y, x2 = x, y2 = y, color = ghost }
        if set then result[#result + 1] = image(x, y, set) end
    end
    if speed == 0 or length == 0 then return end
    for i = 0, platforms - 1 do
        local angle = first + (i + 0.5) * step
        local x, y = place(angle)
        local forward = (speed > 0 and 1 or -1) * arrowLength / 2
        local dx, dy = coWave(angle, forward), -wave(angle, forward)
        result[#result + 1] = arrow(x - dx, y - dy, x + dx, y + dy)
    end
end

-- How far something that swings gets to both sides. "most" is the speed that it keeps, 0 when it slows down.
local function swingRange(speed, pull, most)
    if pull == 0 then return 0, 0 end
    local angle, least, greatest, turns = 0, 0, 0, 0
    for _ = 1, 4000 do
        if math.abs(speed) > most and (speed > 0 and (angle >= 0 and pull > 0) or speed <= 0 and (angle <= 0 and pull < 0)) then
            pull, turns = -pull, turns + 1
            speed = speed + pull
            if turns == 4 then break end
        end
        speed = speed + pull
        angle = angle + speed
        least, greatest = math.min(least, angle), math.max(greatest, angle)
        if greatest - least >= circle * fine then return -circle / 2, circle / 2 end
    end
    return math.floor((least + 7) / fine), math.floor((greatest + 7) / fine)
end

local function wholePulls(speed, pull)
    return pull == 0 and 0 or towardsZero(speed / pull) * pull
end

local function addArc(result, from, to, place)
    if from ~= to then addLine(result, from, to, 24, place) end
end

local function swing(result, obj)
    local length, pull, tilts = obj.user1, obj.user3, obj.user4 > 0
    if pull == 0 then return end
    local top = obj.y - length
    local speed = wholePulls(obj.user2, pull)
    local byHero = 80 -- the strongest push of a hero who jumps on it
    local from, to
    if speed ~= 0 then from, to = swingRange(speed, pull, speed)
    else
        speed = wholePulls(byHero, math.abs(pull))
        from, to = swingRange(speed, math.abs(pull), 0)
        from, to = -math.max(-from, to), math.max(-from, to)
    end
    local function place(angle) return obj.x + wave(angle, length), top + coWave(angle, length) end
    addArc(result, from, to, place)
    for _, angle in ipairs({ from, to }) do
        local x, y = place(angle)
        result[#result + 1] = { kind = "line", x1 = obj.x, y1 = top, x2 = x, y2 = y, color = ghost }
        if angle ~= 0 then result[#result + 1] = image(x, y, nil, tilts and angle or 0) end
    end
end

-- Those that stand on a stalk below them. It bends evenly.
local function stalk(result, obj, length, rest, from, to, addPlatform)
    local bottom = obj.y + length
    local function place(angle) return obj.x + wave(angle, length), bottom - coWave(angle, length) end
    addArc(result, from, to, place)
    addLine(result, 0, 1, 8, function(part)
        return obj.x + wave(rest * part, length * part), bottom - coWave(rest * part, length * part)
    end)
    for _, angle in ipairs({ from, rest, to }) do
        local x, y = place(angle)
        addPlatform(x, y, angle)
    end
end

local heroPush, stalkPull = 99, 3 -- the strongest one

local function flower(result, obj)
    local rest, goesAround, farthest = obj.user2, 1, 120
    local _, far = swingRange(heroPush, stalkPull, 0)
    local from, to = rest - far, rest + far
    if flags.has(obj.smarts, goesAround) then from, to = math.min(-farthest, rest), math.max(farthest, rest) end
    stalk(result, obj, obj.user1, rest, from, to, function(x, y, angle)
        if angle ~= 0 then result[#result + 1] = image(x, y, nil, -angle) end
    end)
end

local function mindbender(result, obj, ctx)
    local _, far = swingRange(heroPush, stalkPull, 0)
    local set = motionSet(obj, ctx, ropes)
    stalk(result, obj, obj.user1, obj.user2, obj.user2 - far, obj.user2 + far, function(x, y) result[#result + 1] = image(x, y, set) end)
end

-- Goes one way once the hero stands on it.
local function skylift(result, obj)
    local unit, speedUp, slowDown, swings = 0x28F, 0x400, 0x200, 2 -- a whole pixel is 0x10000
    local speed, distance = math.abs(obj.user1) * unit, obj.user3
    if speed < 0x100 or distance < 0 then return end
    if not flags.has(obj.smarts, swings) then
        local reached = math.min(speed, math.sqrt(2 * speedUp * distance * 0x10000))
        distance = distance + reached * reached / (2 * slowDown) / 0x10000
    end
    local x = obj.x + towardsZero(distance * (obj.user1 < 0 and -1 or 1))
    local y = obj.y + towardsZero(distance * obj.user2 / math.abs(obj.user1))
    result[#result + 1] = image(x, y)
    result[#result + 1] = arrow(obj.x, obj.y, x, y)
end

local function fallingTree(result, obj)
    local fallsLeft = 1
    local angle = math.min(obj.user1, circle / 4) - circle / 4
    result[#result + 1] = image(obj.x, obj.y, nil, flags.has(obj.smarts, fallsLeft) and -angle or angle)
end

local function looseTree(result, obj)
    local otherWay = 1
    if obj.user1 <= 0 then return end
    result[#result + 1] = image(obj.x, obj.y, nil, (flags.has(obj.smarts, otherWay) and -1 or 1) * obj.user1)
end

local paths = {
    Mega = mega, Rota = rotator, Mind = mindbender, Skyl = skylift, Swin = swing, Flow = flower, Fall = fallingTree,
    Loos = looseTree, Maja = maja
}

return function(obj, ctx)
    local result = {}
    local add = paths[obj.logic:sub(1, 4)]
    if add then add(result, obj, ctx) end
    return result
end

end
