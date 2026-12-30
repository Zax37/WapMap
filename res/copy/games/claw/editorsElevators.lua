local logics = {
    { kind = "standard", logic = "Elevator", label = "Standard", hint = "EditObj_Elevator.Standard_TT" },
    {
        kind = "start", logic = "StartElevator", oneWay = "OneWayStartElevator", label = "Start",
        hint = "EditObj_Elevator.Start_TT"
    },
    { kind = "stop", logic = "StopElevator", label = "Stop", hint = "EditObj_Elevator.Stop_TT" },
    {
        kind = "trigger", logic = "TriggerElevator", oneWay = "OneWayTriggerElevator", label = "Trigger",
        hint = "EditObj_Elevator.Trigger_TT"
    },
}

local function findKind(kind)
    for _, entry in ipairs(logics) do
        if entry.kind == kind then return entry end
    end
end

-- Directions of buttons, from the upper left one. In the parameters of elevators 1, 2 and 3 are up.
local arrowIcons = { "UpLeft", "Up", "UpRight", "Left", false, "Right", "DownLeft", "Down", "DownRight" }

local function directionOptions(getValue, isEnabled)
    local options = {}
    for i, icon in ipairs(arrowIcons) do
        options[i] = icon and { value = getValue(i), icon = icon, enabled = not isEnabled or isEnabled(i) } or
            { gap = true }
    end
    return options
end

local defaultSpeed, defaultDistance = 125, 150
local maxSpeed = 9999

local function isHorizontal(direction) return direction == 4 or direction == 6 end
local function isVertical(direction) return direction == 2 or direction == 8 end
local function isLeft(direction) return direction % 3 == 1 end
local function isUp(direction) return direction < 4 end

-- Pairs of numbers that can keep their ratio.
local function changePair(v, name, field)
    local x, y, lock = name .. "X", name .. "Y", name .. "Lock"
    if field == lock then
        v[name .. "Ratio"] = v[lock] and v[x] ~= 0 and v[y] ~= 0 and v[y] / v[x] or nil
        v[lock] = v[name .. "Ratio"] ~= nil
    elseif v[lock] and field == x then
        v[y] = math.floor(v[x] * v[name .. "Ratio"] + 0.5)
    elseif v[lock] and field == y then
        v[x] = math.floor(v[y] / v[name .. "Ratio"] + 0.5)
    end
end

local function lockPair(v, name)
    v[name .. "Lock"] = v[name .. "X"] ~= 0 and v[name .. "X"] == v[name .. "Y"]
    v[name .. "Ratio"] = v[name .. "Lock"] and 1 or nil
end

local function pairFields(v, name, label, max)
    local horizontal, vertical = isHorizontal(v.direction), isVertical(v.direction)
    return
        { kind = "label", label = label },
        {
            kind = "number", id = name .. "X", label = "EditObj_Elevator.Horizontal", min = 0, max = max,
            enabled = not vertical
        },
        {
            kind = "number", id = name .. "Y", label = "EditObj_Elevator.Vertical", min = 0, max = max,
            enabled = not horizontal
        },
        {
            kind = "checkbox", id = name .. "Lock", label = "EditObj_Elevator.LockAspect_TT", sameRow = true,
            enabled = not horizontal and not vertical and v[name .. "X"] ~= 0 and v[name .. "Y"] ~= 0
        }
end

local function setElevatorLogic(obj, v)
    local kind = findKind(v.kind)
    obj.logic = v.oneWay and kind.oneWay or kind.logic
end

-- Works out the area from the distance and direction, with the elevator in the corner it starts from.
local function placeArea(obj, v)
    local horizontal, vertical = isHorizontal(v.direction), isVertical(v.direction)
    obj.direction = v.direction
    local function useOther(axis, other)
        if v["distance" .. axis] ~= 0 then return end
        v["distance" .. axis] = orDefault(v["distance" .. other], defaultDistance)
        v["speed" .. axis] = v["speed" .. other]
        obj["speed" .. axis] = v["speed" .. axis]
    end
    if not vertical then useOther("X", "Y") end
    if not horizontal then useOther("Y", "X") end

    local x1, y1, x2, y2 = 0, 0, 0, 0
    if not vertical then
        x1 = isLeft(v.direction) and obj.x - v.distanceX or obj.x
        x2 = x1 + v.distanceX
    end
    if not horizontal then
        y1 = isUp(v.direction) and obj.y - v.distanceY or obj.y
        y2 = y1 + v.distanceY
    end
    if horizontal or vertical then
        if vertical and v.oneWay then obj.direction = v.direction == 8 and 2 or 8 end
    elseif v.oneWay then
        -- The area is the target itself.
        if isLeft(v.direction) then x2 = x1 else x1 = x2 end
        if isUp(v.direction) then y2 = y1 else y1 = y2 end
        if v.direction % 3 == 0 then obj.direction = v.direction == 3 and 9 or 3 end
    elseif v.direction ~= 3 then
        obj.direction = 3
    end
    v.area = { x1, y1, x2, y2 }
    setMinMax(obj, v.area)
end

local function isAtEdge(position, from, to)
    return from == 0 and to == 0 or position == from or position == to
end

local elevator = {
    title = "EditObj_Elevator.WinCaption",
    open = function(obj, v)
        v.imageSet = obj.imageSet
        v.kind = "standard"
        for _, kind in ipairs(logics) do
            if obj.logic == kind.logic or obj.logic == kind.oneWay then v.kind = kind.kind end
        end
        local area = getMinMax(obj)
        local function around(from, to, center, size)
            area[from], area[to] = center - math.floor(size / 2), center + math.floor(size / 2)
        end
        if v.kind == "standard" then
            if obj.width > 0 then around(1, 3, obj.x, obj.width) end
            if obj.height > 0 then around(2, 4, obj.y, obj.height) end
        else
            for i = 1, 4 do
                if area[i] == 0 then area[i] = i % 2 == 1 and obj.x or obj.y end
            end
        end
        local width, height = math.max(0, area[3] - area[1]), math.max(0, area[4] - area[2])
        if obj.direction == 0 then
            obj.direction = width ~= 0 and height ~= 0 and 3 or width ~= 0 and 6 or height ~= 0 and 2 or 0
        end
        local kind = findKind(v.kind)
        v.oneWay = kind.oneWay ~= nil and (obj.logic == kind.oneWay or
            width == 0 and height == 0 and area[1] ~= 0 and area[4] ~= 0)
        v.mode = obj.direction ~= 0 and isAtEdge(obj.x, area[1], area[3]) and isAtEdge(obj.y, area[2], area[4]) and
            "automatic" or "manual"

        v.distanceX, v.distanceY = width, height
        lockPair(v, "distance")
        local function readSpeed(speed)
            if speed == 0 then return defaultSpeed end
            if speed < 0 then return obj.logic == "Elevator" and 0 or maxSpeed end
            return math.min(speed, maxSpeed)
        end
        if obj.speedX == 0 then obj.speedX = defaultSpeed end
        if obj.speedY == 0 then obj.speedY = defaultSpeed end
        v.speedX, v.speedY = readSpeed(obj.speedX), readSpeed(obj.speedY)
        lockPair(v, "speed")

        -- Pointing out of the area is the same as pointing away from the edge.
        v.direction = obj.direction
        if v.mode == "automatic" then
            local leftSide, rightSide = obj.x == area[1], obj.x == area[3]
            if leftSide and v.direction % 3 == 1 then v.direction = v.direction + 2
            elseif rightSide and v.direction % 3 == 0 then v.direction = v.direction - 2 end
            if obj.y == area[2] and v.direction < 4 then v.direction = v.direction + 6
            elseif obj.y == area[4] and v.direction > 6 then v.direction = v.direction - 6 end
        end

        obj.width, obj.height = 0, 0
        v.area = area
        setMinMax(obj, area)
        defaultZ(obj, 2000)
    end,
    layout = function(obj, v, ctx)
        local imageSets = availableWith(ctx, "elevators", v.imageSet)
        local kinds = {}
        for i, kind in ipairs(logics) do kinds[i] = { value = kind.kind, label = kind.label, hint = kind.hint } end
        local automatic = v.mode == "automatic"
        local distance, distanceX, distanceY, distanceLock = pairFields(v, "distance", "EditObj_Elevator.Distance", maxInt)
        local speed, speedX, speedY, speedLock = pairFields(v, "speed", "EditObj_Elevator.Speed", maxInt)
        local function isTooSlow(number) return number.enabled and v[number.id] > 0 and v[number.id] < 60 end
        return {
            { kind = "imageChoice", id = "imageSet", options = imageOptions(imageSets, 0, ctx), columns = 6 },
            { kind = "choice", id = "kind", options = kinds },
            {
                kind = "checkbox", id = "oneWay", label = "EditObj_Elevator.OneWay",
                hint = "EditObj_Elevator.OneWayDesc", enabled = findKind(v.kind).oneWay ~= nil
            },
            { kind = "separator" },
            {
                kind = "choice", id = "mode", label = "EditObj_Elevator.MoveArea",
                options = {
                    { value = "automatic", label = "EditObj_Elevator.Automatic" },
                    { value = "manual", label = "EditObj_Elevator.Manual" },
                }
            },
            automatic and distance, automatic and distanceX, automatic and distanceY, automatic and distanceLock,
            not automatic and
                { kind = "area", id = "area", invalid = isInvalidArea(v.area, true, true) },
            {
                kind = "choice", id = "direction", label = "EditObj_Elevator.Direction", columns = 3,
                options = directionOptions(function(i) return i end, function(i)
                    return v.kind == "standard" or not automatic or i ~= 3 and i ~= 7 or i == v.direction
                end)
            },
            { kind = "separator" },
            speed, speedX, speedY, speedLock,
            v.kind ~= "standard" and (isTooSlow(speedX) or isTooSlow(speedY)) and
                { kind = "label", label = "EditObj_Elevator.SpeedWarning" },
        }
    end,
    changed = function(obj, v, ctx, field)
        local place = false
        if field == "imageSet" then
            obj.imageSet = v.imageSet
        elseif field == "kind" then
            local wasOneWay = v.oneWay
            if not findKind(v.kind).oneWay then v.oneWay = false end
            setElevatorLogic(obj, v)
            place = wasOneWay ~= v.oneWay
        elseif field == "oneWay" or field == "mode" then
            setElevatorLogic(obj, v)
            place = true
        elseif field == "area" then
            setMinMax(obj, v.area)
        elseif field == "direction" then
            obj.direction = v.direction
            place = true
        elseif field:find("^distance") then
            changePair(v, "distance", field)
            place = field ~= "distanceLock" and (v[field] ~= 0)
        else
            changePair(v, "speed", field)
            obj.speedX, obj.speedY = v.speedX, v.speedY
        end
        if place and v.mode == "automatic" and v.direction ~= 0 then placeArea(obj, v) end
    end,
    moved = function(obj, v, ctx)
        if v.mode ~= "automatic" then return end
        for i = 1, 4 do
            if v.area[i] ~= 0 then v.area[i] = v.area[i] + (i % 2 == 1 and ctx.movedX or ctx.movedY) end
        end
        setMinMax(obj, v.area)
    end,
    save = function() end,
    next = function() end,
}

-- Path elevators

local function writePath(obj, steps)
    obj.powerup = 0
    local rects, numbers = { "moveRect", "hitRect", "attackRect", "clipRect" }, {}
    for _, step in ipairs(steps) do
        if step[1] ~= 0 and step[2] ~= 0 then
            numbers[#numbers + 1] = step[1]
            numbers[#numbers + 1] = step[2]
        end
    end
    for i, name in ipairs(rects) do
        local first = (i - 1) * 4
        obj[name] = toRect({
            numbers[first + 1] or 0, numbers[first + 2] or 0, numbers[first + 3] or 0, numbers[first + 4] or 0
        })
    end
end

-- The same as writePath, for objects made next to the edited one.
local function pathFields(steps, x, y)
    local fields = { x = x, y = y }
    writePath(fields, steps)
    return fields
end

-- Where the elevator is after a number of steps, from the place it starts at.
local function pathOffset(steps, count)
    local x, y = 0, 0
    for i = 1, count or #steps do
        local moveX, moveY = pathStepMove(steps[i])
        x, y = x + moveX, y + moveY
    end
    return x, y
end

local function isClosed(steps)
    local x, y = pathOffset(steps)
    return x == 0 and y == 0
end

local function copySteps(steps)
    local copy = {}
    for i, step in ipairs(steps) do copy[i] = { step[1], step[2] } end
    return copy
end

local function sign(n) return n > 0 and 1 or n < 0 and -1 or 0 end

-- The direction on the numeric keypad.
local function toDirection(x, y)
    return (1 - sign(y)) * 3 + sign(x) + 2
end

-- Adds steps back to the start, replacing the last ones if there would be too many. Also returns whether any was lost.
local function closePath(steps)
    local lost = false
    steps = copySteps(steps)
    while #steps > 0 do
        local result = copySteps(steps)
        local x, y = pathOffset(result)
        x, y = -x, -y
        while x ~= 0 or y ~= 0 do
            local distance = x ~= 0 and y ~= 0 and math.min(math.abs(x), math.abs(y)) or math.max(math.abs(x), math.abs(y))
            local direction = toDirection(x, y)
            local last = result[#result]
            if last[1] == direction then last[2] = last[2] + distance
            else result[#result + 1] = { direction, distance } end
            x, y = x - sign(x) * distance, y - sign(y) * distance
        end
        if #result <= maxPathSteps then return result, lost end
        steps[#steps] = nil
        lost = true
    end
    return { { waitDirection, 0 } }, true
end

-- The same path travelled backwards, or its mirror image.
local function invertPath(steps, horizontally, vertically)
    local result = {}
    for i = #steps, 1, -1 do
        local direction = steps[i][1]
        local column, row = (direction - 1) % 3 - 1, math.floor((direction - 1) / 3) - 1
        if horizontally then column = -column end
        if vertically then row = -row end
        result[#result + 1] = { (row + 1) * 3 + column + 2, steps[i][2] }
    end
    return result
end

-- The closest of the 8 directions and the distance to a point.
local function toStep(x, y)
    local width, height = math.abs(x), math.abs(y)
    if width == 0 and height == 0 then return nil end
    if 2 * width > 5 * height then return { x > 0 and 6 or 4, width } end
    if 2 * width < height then return { y > 0 and 2 or 8, height } end
    return { toDirection(x, y), math.max(width, height) }
end

local function selectStep(v, step)
    v.step = math.max(1, math.min(step, #v.steps))
    local selected = v.steps[v.step]
    v.action = selected[1] == waitDirection and "wait" or "move"
    v.direction, v.amount = selected[1], selected[2]
end

local pathElevator = {
    title = "EditObj_ElevPath.WinCaption",
    open = function(obj, v)
        v.imageSet = obj.imageSet
        v.speed = obj.speed == 0 and defaultSpeed or obj.speed
        v.steps = {}
        for _, step in ipairs(readElevatorPath(obj)) do
            if step[2] ~= 0 and #v.steps < maxPathSteps then v.steps[#v.steps + 1] = step end
        end
        if #v.steps == 0 then v.steps[1] = { waitDirection, 0 } end
        writePath(obj, v.steps)
        selectStep(v, 1)
    end,
    layout = function(obj, v, ctx)
        local imageSets = availableWith(ctx, "elevators", v.imageSet)

        local wait = v.action == "wait"
        local closed = isClosed(v.steps)
        local _, loses = closePath(v.steps)
        local steps = {}
        for i, step in ipairs(v.steps) do
            local x, y = pathStepMove(step)
            steps[i] = {
                value = i,
                label = step[1] == waitDirection and
                    string.format("%d. {EditObj_ElevPath.Wait} (%d ms)", i, step[2]) or
                    string.format("%d. {EditObj_ElevPath.Move} (X: %d, Y: %d)", i, x, y)
            }
        end
        local fields = {
            confirm = not closed and "EditObj_ElevPath.MsgDifferentEnd" or nil,
            { kind = "imageChoice", id = "imageSet", options = imageOptions(imageSets, 0, ctx), columns = 6 },
            { kind = "number", id = "speed", label = "EditObj_ElevPath.Speed", min = 0, max = maxInt },
            { kind = "separator" },
            { kind = "list", id = "step", label = "EditObj_ElevPath.Steps", rows = maxPathSteps, options = steps },
            { kind = "button", id = "add", label = "EditObj_ElevPath.AddStep", enabled = #v.steps < maxPathSteps },
            {
                kind = "button", id = "delete", label = "EditObj_ElevPath.DeleteStep", sameRow = true,
                enabled = #v.steps > 1
            },
            {
                kind = "choice", id = "action", label = "EditObj_ElevPath.Type",
                options = {
                    { value = "move", label = "EditObj_ElevPath.Move" },
                    { value = "wait", label = "EditObj_ElevPath.Wait" },
                }
            },
            {
                kind = "number", id = "amount", min = 0, max = maxInt,
                label = wait and "EditObj_ElevPath.WaitTime" or "EditObj_ElevPath.Movement"
            },
            not wait and {
                kind = "choice", id = "direction", label = "EditObj_ElevPath.Direction", columns = 3,
                options = directionOptions(function(i) return (2 - math.floor((i - 1) / 3)) * 3 + (i - 1) % 3 + 1 end)
            },
            { kind = "separator" },
            { kind = "button", id = "invertX", label = "EditObj_ElevPath.InvertChainX", enabled = closed },
            { kind = "button", id = "invertY", label = "EditObj_ElevPath.InvertChainY", enabled = closed, sameRow = true },
            { kind = "button", id = "invert", label = "EditObj_ElevPath.InvertChain", enabled = closed },
            {
                kind = "button", id = "close", label = "EditObj_ElevPath.CloseChain", enabled = not closed,
                sameRow = true, confirm = loses and "EditObj_ElevPath.MsgCloseChainStepCut" or nil
            },
            {
                kind = "button", id = "generate", label = "EditObj_ElevPath.GenerateChain", enabled = closed,
                saves = true, confirm = v.edited and "EditObj_ElevPath.MsgGenChainChangesMade" or nil
            },
        }
        for i, step in ipairs(v.steps) do
            local x, y = pathOffset(v.steps, i)
            v["end" .. i] = { obj.x + x, obj.y + y }
            -- One in the place of the elevator itself would make it impossible to drag.
            if step[1] ~= waitDirection and (x ~= 0 or y ~= 0 or i == v.step) then
                fields[#fields + 1] = { kind = "handle", id = "end" .. i }
            end
        end
        return fields
    end,
    changed = function(obj, v, ctx, field)
        v.edited = field ~= "step" and field ~= "generate" or v.edited
        local selected = v.steps[v.step]
        local dragged = tonumber(field:match("^end(%d)$"))
        if field == "imageSet" then
            obj.imageSet = v.imageSet
        elseif field == "step" then
            selectStep(v, v.step)
        elseif field == "add" then
            table.insert(v.steps, v.step + 1, { 2, 100 })
            selectStep(v, v.step + 1)
        elseif field == "delete" then
            table.remove(v.steps, v.step)
            selectStep(v, v.step)
        elseif field == "action" then
            v.steps[v.step] = { v.action == "wait" and waitDirection or 2, 100 }
            selectStep(v, v.step)
        elseif field == "amount" then
            selected[2] = v.amount
        elseif field == "direction" then
            selected[1] = v.direction
        elseif field == "invertX" then
            v.steps = invertPath(v.steps, false, true)
        elseif field == "invertY" then
            v.steps = invertPath(v.steps, true, false)
        elseif field == "invert" then
            v.steps = invertPath(v.steps, true, true)
        elseif field == "close" then
            v.steps = closePath(v.steps)
        elseif field == "generate" then
            v.generate = true
        elseif dragged then
            local x, y = pathOffset(v.steps, dragged - 1)
            local target = v[field]
            local step = toStep(target[1] - obj.x - x, target[2] - obj.y - y)
            if step then v.steps[dragged] = step end
            v.step = dragged
        end
        selectStep(v, v.step)
        writePath(obj, v.steps)
    end,
    -- A chain is an elevator at the end of every step, all of them moving along the same path.
    others = function(obj, v)
        local result = {}
        if not v.generate then return result end
        local steps = copySteps(v.steps)
        local x, y = obj.x, obj.y
        for _ = 1, #v.steps - 1 do
            local moveX, moveY = pathStepMove(steps[1])
            local first = table.remove(steps, 1)
            steps[#steps + 1] = first
            if first[1] ~= waitDirection then
                x, y = x + moveX, y + moveY
                local elevator = pathFields(steps, x, y)
                elevator.speed = orDefault(v.speed, defaultSpeed)
                result[#result + 1] = elevator
            end
        end
        return result
    end,
    overlay = function(obj, v) return drawElevatorPath(obj, v.steps, v.step) end,
    save = function(obj, v)
        obj.speed = orDefault(v.speed, defaultSpeed)
    end,
}

return { elevator = elevator, pathElevator = pathElevator }
