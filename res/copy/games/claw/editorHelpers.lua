-- Used by more than one editor.

maxInt = 2147483647

function contains(list, value)
    for _, item in ipairs(list) do
        if item == value then return true end
    end
    return false
end

function orDefault(value, default)
    return value > 0 and value or default
end

-- The index is of the image shown for a set, or a function that gives it.
function imageOptions(imageSets, index, ctx)
    local options, names, repeated = {}, {}, false
    for _, imageSet in ipairs(imageSets) do
        repeated = repeated or names[baseName(imageSet)]
        names[baseName(imageSet)] = true
    end
    for i, imageSet in ipairs(imageSets) do
        options[i] = {
            value = imageSet, imageSet = imageSet,
            index = type(index) == "function" and index(imageSet) or index,
            hint = repeated and originText(ctx, imageSet) or nil -- levels have different ones under the same name
        }
    end
    return options
end

-- A choice of what the object looks like. It's there also when the map only has one, as it shows what others would be.
function imageSetField(ctx, imageSets, index, label)
    return #imageSets > 0 and
        { kind = "imageChoice", id = "imageSet", label = label, options = imageOptions(imageSets, index, ctx), columns = 6 }
end

-- For objects that only one level has: a choice when the map has its own ones too.
function otherImageSetField(ctx, kind, imageSet)
    local imageSets = availableWith(ctx, kind, imageSet)
    return #imageSets > 1 and imageSetField(ctx, imageSets, 0)
end

-- Objects that appear and disappear in a cycle. A cycle offset of 750, 1500 or 2250 ms is a separate logic with 2, 3 or
-- 4 at the end of its name.
local cycle = 1500
local presetStep = 750

function readTimes(obj, v, logic, otherName)
    v.timeOn = orDefault(obj.speedX, cycle)
    v.timeOff = orDefault(obj.speedY, cycle)
    local preset = obj.logic:match("^" .. logic .. "([234])$") or
        (otherName and obj.logic:match("^" .. otherName .. "([234])$"))
    v.delay = preset and (tonumber(preset) - 1) * presetStep or math.max(0, obj.speed)
    v.increment = 250
end

function saveTimes(obj, v, logic)
    obj.speedX = v.timeOn == cycle and 0 or v.timeOn
    obj.speedY = v.timeOff == cycle and 0 or v.timeOff
    if obj.logic == "SlidingElevator" then -- has no variants
        obj.speed = v.delay
        return
    end
    obj.logic, obj.speed = logic, v.delay
    for i = 1, 3 do
        if v.delay == i * presetStep then obj.logic, obj.speed = logic .. (i + 1), 0 end
    end
end

function timeFields(section)
    return
        { kind = "number", id = "timeOn", label = section .. ".TimeOn", min = 0, max = maxInt },
        { kind = "number", id = "timeOff", label = section .. ".TimeOff", min = 0, max = maxInt },
        { kind = "number", id = "delay", label = section .. ".Delay", min = 0, max = maxInt },
        { kind = "number", id = "increment", label = section .. ".Delay", min = 0, max = maxInt, forNext = true }
end

function incrementDelay(obj, v)
    v.delay = v.delay + v.increment
end

-- Only a new object gets the usual image set. Others keep what they have, also when the editor can't show it.
function pickImageSet(obj, v, ctx, imageSets)
    if ctx.isNew and imageSets[1] and not ctx.hasImageSet(obj.imageSet) then obj.imageSet = imageSets[1] end
    v.imageSet = obj.imageSet
end

function applyImageSet(obj, v, ctx, field)
    if field == "imageSet" then obj.imageSet = v.imageSet end
end

-- Gives objects without a Z coordinate the usual one.
function defaultZ(obj, z)
    if obj.z == 0 then obj.z = z end
end

-- Whether a rectangle typed in by the user is wrong. allowEmpty permits all zeros, allowEmptyAxis zeros on one axis.
function isInvalidArea(area, allowEmpty, allowEmptyAxis)
    local x1, y1, x2, y2 = area[1], area[2], area[3], area[4]
    if allowEmpty and x1 == 0 and y1 == 0 and x2 == 0 and y2 == 0 then return false end
    local function invalid(from, to)
        if allowEmptyAxis and from == 0 and to == 0 then return false end
        return from <= 0 or to <= 0 or from > to
    end
    return invalid(x1, x2) or invalid(y1, y2)
end

function toList(rect)
    return { rect.x1, rect.y1, rect.x2, rect.y2 }
end

function toRect(list)
    return { x1 = list[1], y1 = list[2], x2 = list[3], y2 = list[4] }
end

function setMinMax(obj, list)
    obj.minX, obj.minY, obj.maxX, obj.maxY = list[1], list[2], list[3], list[4]
end

function getMinMax(obj)
    return { obj.minX, obj.minY, obj.maxX, obj.maxY }
end

function hasFlag(flags, flag)
    return math.floor(flags / flag) % 2 == 1
end

flags = {
    draw = { noDraw = 1, mirror = 2, invert = 4 },
    dynamic = { noHit = 1, alwaysActive = 2, safe = 4, autoHitDamage = 8 },
}

-- Up to 9 items kept in the powerup field and two rectangles, 0 where there is none.
function readItems(obj)
    local a, b = obj.userRect1, obj.userRect2
    local result = { obj.powerup, a.x1, a.y1, a.x2, a.y2, b.x1, b.y1, b.x2, b.y2 }
    for i = 1, 9 do result[i] = findItem(result[i]) or result[i] end -- unknown ones stay
    return result
end

function writeItems(obj, items)
    local function item(i) return items[i] or 0 end
    obj.powerup = item(1)
    obj.userRect1 = { x1 = item(2), y1 = item(3), x2 = item(4), y2 = item(5) }
    obj.userRect2 = { x1 = item(6), y1 = item(7), x2 = item(8), y2 = item(9) }
end

-- The same items without empty slots between them.
function compactItems(items)
    local result = {}
    for i = 1, 9 do
        if items[i] and items[i] ~= 0 then result[#result + 1] = items[i] end
    end
    for i = #result + 1, 9 do result[i] = 0 end
    return result
end

function hasItem(items, id)
    for _, item in ipairs(items) do
        if item == id then return true end
    end
    return false
end

warpItem = 32
