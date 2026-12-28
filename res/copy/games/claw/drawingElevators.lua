-- Where elevators go. A selected elevator is drawn at the places it turns back at, joined with arrows.

local normal, broken = 0x77FFFFFF, 0x77FF7777
local defaultSpeed = 125

local function orIfZero(value, default)
    return value == 0 and default or value
end

local function towardsZero(n)
    return n < 0 and math.ceil(n) or math.floor(n)
end

local function elevatorAt(x, y, color)
    return { kind = "image", x1 = x, y1 = y, color = color }
end

local function arrow(x1, y1, x2, y2, color, twoHeaded)
    return { kind = "arrow", x1 = x1, y1 = y1, x2 = x2, y2 = y2, color = color, twoHeaded = twoHeaded }
end

-- The area of the elevator's center.
local function elevatorArea(obj, ctx)
    local width, height = obj.width, obj.height
    local area = { x1 = obj.minX, y1 = obj.minY, x2 = obj.maxX, y2 = obj.maxY }
    local function around(from, to, center, size)
        area[from], area[to] = center - math.floor(size / 2), center + math.floor(size / 2)
    end
    local function orPosition(from, to, position)
        if area[from] == 0 then area[from] = position end
        if area[to] == 0 then area[to] = position end
    end

    if obj.logic == "StandardElevator" then
        if width == 0 and obj.minX > 0 then width = obj.minX end
        if height == 0 and obj.maxX > 0 then height = obj.maxX end
        if width <= 0 then width = 128 end
        around("x1", "x2", obj.x, width)
        if height <= 0 then
            height = 0
            orPosition("y1", "y2", obj.y)
        else
            around("y1", "y2", obj.y, height)
        end
    elseif obj.logic == "Elevator" then
        if width > 0 then around("x1", "x2", obj.x, width) end
        if height > 0 then around("y1", "y2", obj.y, height) end
        if area.x2 - area.x1 < 1 then area.x1, area.x2 = 0, 0 end
        if area.y2 - area.y1 < 1 then area.y1, area.y2 = 0, 0 end
    else
        orPosition("x1", "x2", obj.x)
        orPosition("y1", "y2", obj.y)
    end

    -- The area is dragged together with the object.
    local function drag(edge, distance)
        if area[edge] ~= 0 then area[edge] = area[edge] + distance end
    end
    if width == 0 then
        drag("x1", ctx.movedX)
        drag("x2", ctx.movedX)
    end
    if height == 0 then
        drag("y1", ctx.movedY)
        drag("y2", ctx.movedY)
    end
    return area
end

-- Elevators that start, stop or are triggered by the player. They go to one corner of the area first, then to the other.
local function drawTriggered(result, obj, area)
    local x, y, direction = obj.x, obj.y, obj.direction
    local speedX, speedY = obj.speedX, obj.speedY
    local returns = not obj.logic:find("OneWay", 1, true)
    local color = normal
    local tooSlow = false
    local function checkSpeed(speed)
        if speed == 0 then return defaultSpeed end
        if speed < 60 then tooSlow, color = true, broken end
        return math.min(speed, 9999)
    end
    speedX, speedY = checkSpeed(speedX), checkSpeed(speedY)
    if direction == 8 or direction == 2 then speedX = 0 end
    if direction == 6 or direction == 4 then speedY = 0 end

    local back
    if direction == 2 or direction == 3 or direction == 6 then
        back = returns and x >= area.x2 and y >= area.y2
    else
        back = not (returns and x <= area.x1 and y <= area.y1)
    end
    local function corner(first)
        if first then return area.x1, area.y1 end
        return area.x2, area.y2
    end
    local function add(command) result[#result + 1] = command end
    local targetX, targetY = corner(back)
    local nextX, nextY = corner(not back)

    -- One axis only: a shifted position on the other one means that the elevator gets stuck.
    local function straight(from, to, last, across, acrossTo, acrossLast, point)
        if back and from < to or not back and from > to then return end
        if across ~= acrossTo or across ~= acrossLast then
            color = broken
            returns = across == acrossTo
        elseif from ~= last then
            returns = false
        end
        local function join(a, b, twoHeaded)
            local x1, y1 = point(a)
            local x2, y2 = point(b)
            add(elevatorAt(x2, y2, color))
            add(arrow(x1, y1, x2, y2, color, twoHeaded))
        end
        if from ~= to then join(from, to, returns) end
        if tooSlow or not back and across < acrossTo or back and across > acrossTo then return end
        if from ~= last then join(to, last, false) end
    end
    if speedY == 0 then
        return straight(x, targetX, nextX, y, targetY, nextY, function(position) return position, y end)
    elseif speedX == 0 then
        return straight(y, targetY, nextY, x, targetX, nextX, function(position) return x, position end)
    end

    -- Goes diagonally until it reaches one of the edges, then along it. Returns false at the end of the path.
    local function travel()
        local travelX, travelY = targetX - x, targetY - y
        if back and travelX > 0 or not back and travelX < 0 then travelX = 0 end
        if back and travelY > 0 or not back and travelY < 0 then travelY = 0 end
        if travelX == 0 and travelY == 0 then return false end
        if travelX ~= 0 and travelY ~= 0 then
            if math.abs(travelX) / speedX > math.abs(travelY) / speedY then
                travelX = towardsZero(math.abs(travelY) * speedX / speedY) * (travelX < 0 and -1 or 1)
            else
                travelY = towardsZero(math.abs(travelX) * speedY / speedX) * (travelY < 0 and -1 or 1)
            end
        end
        local fromX, fromY = x, y
        x, y = x + travelX, y + travelY
        add(elevatorAt(x, y, color))
        if x ~= targetX and travelX ~= 0 or y ~= targetY and travelY ~= 0 then
            add(arrow(fromX, fromY, x, y, color))
            if math.abs(targetX - x) > 1 or math.abs(targetY - y) > 1 then
                add(elevatorAt(targetX, targetY, color))
                add(arrow(x, y, targetX, targetY, color))
                x, y = targetX, targetY
            end
        else
            local closed = nextX == fromX and nextY == fromY
            add(arrow(fromX, fromY, x, y, color, closed))
            if closed then return false end
        end
        return true
    end
    local function turnBack()
        back = not back
        targetX, targetY, nextX, nextY = nextX, nextY, targetX, targetY
        return travel()
    end
    local startX, startY = x, y
    if not travel() or tooSlow or not returns then return end
    local secondX, secondY = x, y
    if not turnBack() or x == startX and y == startY then return end
    if not turnBack() or x == startX and y == startY or x == secondX and y == secondY then return end
    turnBack()
end

-- The usual elevator, which bounces off the edges of its area.
local function drawElevator(result, obj, area)
    local function isRange(from, to) return from ~= 0 and to ~= 0 and from <= to end
    if not isRange(area.x1, area.x2) and not isRange(area.y1, area.y2) then return end
    local function add(command) result[#result + 1] = command end
    local width, height, direction = area.x2 - area.x1, area.y2 - area.y1, obj.direction
    local left = direction == 7 or direction == 4 or direction == 1
    local up = direction == 7 or direction == 8 or direction == 9

    if width == 0 or height == 0 then
        local vertical = width == 0
        local x1, y1, x2, y2 = area.x1, obj.y, area.x2, obj.y
        if vertical then x1, y1, x2, y2 = obj.x, area.y1, obj.x, area.y2 end
        if x1 ~= obj.x or y1 ~= obj.y then add(elevatorAt(x1, y1, normal)) end
        if x2 ~= obj.x or y2 ~= obj.y then add(elevatorAt(x2, y2, normal)) end
        add(arrow(x1, y1, x2, y2, normal, true))
        return
    end

    local inCorner = (obj.x <= area.x1 or obj.x >= area.x2) and (obj.y <= area.y1 or obj.y >= area.y2)
    if width == height and obj.speedX == obj.speedY and (inCorner or obj.x - area.x1 == obj.y - area.y1) then
        local x = math.max(area.x1, math.min(obj.x, area.x2))
        local y = math.max(area.y1, math.min(obj.y, area.y2))
        local function flipX() x = x == area.x1 and area.x2 or area.x1 end
        local function flipY() y = y == area.y1 and area.y2 or area.y1 end
        if left then flipX() end
        if up then flipY() end
        local function cross()
            if direction ~= 2 and direction ~= 8 then flipX() end
            if direction ~= 4 and direction ~= 6 then flipY() end
        end
        local startX, startY = x, y
        add(elevatorAt(x, y, normal))
        cross()
        local endX, endY = x, y
        add(elevatorAt(x, y, normal))
        cross()
        local closed = x == startX and y == startY
        add(arrow(startX, startY, endX, endY, normal, closed))
        if not closed then add(arrow(endX, endY, x, y, normal, true)) end
        return
    end

    width, height = math.max(0, width), math.max(0, height)
    local speedX = width == 0 and 0 or orIfZero(obj.speedX, defaultSpeed)
    local speedY = height == 0 and 0 or orIfZero(obj.speedY, defaultSpeed)
    if speedX <= 0 and speedY <= 0 then return end

    -- Distances travelled along each axis; a full cycle goes there and back.
    local movedX = math.min(math.max(obj.x - area.x1, 0), width) + (left and width or 0)
    local movedY = math.min(math.max(obj.y - area.y1, 0), height) + (up and height or 0)
    local function position(moved, from, size, other)
        if size == 0 then return other end
        moved = moved % (2 * size)
        return from + (moved <= size and moved or 2 * size - moved)
    end
    local lastX, lastY
    local startX, startY
    for i = 1, 32 do
        local x, y = position(movedX, area.x1, width, obj.x), position(movedY, area.y1, height, obj.y)
        add(elevatorAt(x, y, normal))
        if lastX then add(arrow(lastX, lastY, x, y, normal)) end
        if x == startX and y == startY then return end
        lastX, lastY = x, y
        startX, startY = startX or x, startY or y

        if speedX <= 0 then
            movedY = movedY + height - movedY % height
        elseif speedY <= 0 then
            movedX = movedX + width - movedX % width
        else
            local leftX, leftY = width - movedX % width, height - movedY % height
            if leftX / speedX < leftY / speedY then
                movedX, movedY = movedX + leftX, movedY + math.floor(leftX * speedY / speedX)
            else
                movedX, movedY = movedX + math.floor(leftY * speedX / speedY), movedY + leftY
            end
        end
    end
end

function elevatorOverlay(obj, ctx)
    local area = elevatorArea(obj, ctx)
    local hasArea = area.x1 ~= 0 or area.y1 ~= 0 or area.x2 ~= 0 or area.y2 ~= 0
    local result = { hasArea and areaOf(area) or false }
    local draw = obj.logic == "Elevator" and drawElevator or drawTriggered
    draw(result, obj, area)
    return result
end

-- Path elevators. A step is { direction, distance }, with directions as on the numeric keypad; 5 waits for "distance" ms.
maxPathSteps = 8
waitDirection = 5

function pathStepMove(step)
    local direction, distance = step[1], step[2]
    if direction < 1 or direction > 9 then return 0, 0 end
    return ((direction - 1) % 3 - 1) * distance, (1 - math.floor((direction - 1) / 3)) * distance
end

local pathPresets = {
    { { 6, 100 }, { 7, 100 }, { 6, 100 }, { 1, 100 } },
    { { 6, 100 }, { 7, 100 }, { 5, 1000 }, { 6, 100 }, { 1, 100 } },
}

function readElevatorPath(obj)
    local steps = {}
    for i, step in ipairs(pathPresets[obj.powerup] or {}) do steps[i] = { step[1], step[2] } end
    if #steps > 0 then return steps end
    for _, r in ipairs({ obj.moveRect, obj.hitRect, obj.attackRect, obj.clipRect }) do
        steps[#steps + 1] = { r.x1, r.y1 }
        steps[#steps + 1] = { r.x2, r.y2 }
    end
    return steps
end

-- "selected" is the number of the step being edited.
function drawElevatorPath(obj, steps, selected)
    local result = { boundsOf(obj) or false }
    local function add(command) result[#result + 1] = command end
    local spacing, arrowLength = 12, 37
    local x, y = obj.x, obj.y
    for i, step in ipairs(steps) do
        local direction, distance = step[1], step[2]
        if direction < 1 or direction > 9 then break end
        if direction ~= waitDirection then
            local signX, signY = pathStepMove({ direction, 1 })
            local moveX, moveY = pathStepMove(step)
            local fromX, fromY = x + spacing * signX, y + spacing * signY
            add(arrow(fromX, fromY, x + moveX - (signY == 0 and spacing * signX or 0),
                y + moveY - (signX == 0 and spacing * signY or 0), i == selected and 0xFFFFAE00 or 0xAAFFFFFF))
            if math.sqrt(moveX * moveX + moveY * moveY) > 2 * spacing + arrowLength then
                add({
                    kind = "text", text = "ObjProp.Movement", values = { moveX, moveY }, centered = true, offsetY = -10,
                    x1 = x + moveX / 2, y1 = y + moveY / 2
                })
            end
            x, y = x + moveX, y + moveY
            if x ~= obj.x or y ~= obj.y then
                local highlighted = i == selected or i + 1 == selected
                add(elevatorAt(x, y, highlighted and 0xFFFFFFFF or normal))
                add({ kind = "text", values = { i }, large = true, x1 = x, y1 = y })
            end
        end
    end
    return result
end
