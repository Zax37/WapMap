-- "Easy edit" windows. For each editor:
--   open(obj, v, ctx)     prepares the object and fills v, the values of the fields,
--   layout(obj, v, ctx)   returns the fields to show; called again after every change,
--   changed(obj, v, ctx, field)  reacts to a change right away, so that it's visible on the map,
--   save(obj, v, ctx)     stores the values in the object,
--   next(obj, v, ctx)     prepares the values for another object placed after this one.
--
-- Editors that aren't here yet: curse, pathElevator, checkpoint, cannon, crumblingPeg, statue, crate, treasure,
-- health, powerup, decoration, springboard, soundTrigger, projectile, elevator, crabNest, shake, laser, stalactite,
-- lavaHand, ambient, enemy, text. Until then they are still built into WapMap.

local maxInt = 2147483647

local function orDefault(value, default)
    return value > 0 and value or default
end

local function imageOptions(imageSets, index)
    local options = {}
    for i, imageSet in ipairs(imageSets) do options[i] = { value = imageSet, imageSet = imageSet, index = index } end
    return options
end

-- Objects that appear and disappear in a cycle. A cycle offset of 750, 1500 or 2250 ms is a separate logic with 2, 3 or
-- 4 at the end of its name.
local cycle = 1500
local presetStep = 750

local function readTimes(obj, v, logic, otherName)
    v.timeOn = orDefault(obj.speedX, cycle)
    v.timeOff = orDefault(obj.speedY, cycle)
    local preset = obj.logic:match("^" .. logic .. "([234])$") or
        (otherName and obj.logic:match("^" .. otherName .. "([234])$"))
    v.delay = preset and (tonumber(preset) - 1) * presetStep or math.max(0, obj.speed)
    v.increment = 250
end

local function saveTimes(obj, v, logic)
    obj.speedX = v.timeOn == cycle and 0 or v.timeOn
    obj.speedY = v.timeOff == cycle and 0 or v.timeOff
    obj.logic, obj.speed = logic, v.delay
    for i = 1, 3 do
        if v.delay == i * presetStep then obj.logic, obj.speed = logic .. (i + 1), 0 end
    end
end

local function timeFields(section)
    return
        { kind = "number", id = "timeOn", label = section .. ".TimeOn", min = 0, max = maxInt },
        { kind = "number", id = "timeOff", label = section .. ".TimeOff", min = 0, max = maxInt },
        { kind = "number", id = "delay", label = section .. ".Delay", min = 0, max = maxInt },
        { kind = "number", id = "increment", label = section .. ".Delay", min = 0, max = maxInt, forNext = true }
end

local function incrementDelay(obj, v)
    v.delay = v.delay + v.increment
end

local function pickImageSet(obj, v, ctx, imageSets)
    if imageSets[1] and not ctx.hasImageSet(obj.imageSet) then obj.imageSet = imageSets[1] end
    v.imageSet = obj.imageSet
end

local function applyImageSet(obj, v, ctx, field)
    if field == "imageSet" then obj.imageSet = v.imageSet end
end

return {
    breakPlank = {
        title = "EditObj_BreakPlank.WinCaption",
        open = function(obj, v)
            v.delay = obj.counter
            v.width = obj.width
        end,
        layout = function()
            return {
                { kind = "number", id = "delay", label = "EditObj_BreakPlank.Delay" },
                { kind = "number", id = "width", label = "EditObj_BreakPlank.Width" },
            }
        end,
        changed = function(obj, v, ctx, field)
            if field == "width" then obj.width = v.width end
        end,
        save = function(obj, v)
            obj.counter = v.delay
        end,
    },

    rope = {
        title = "EditObj_Rope.WinCaption",
        open = function(obj, v)
            v.animated = obj.logic == "AniRope"
            v.speed = obj.speedX == 0 and 3000 or obj.speedX
            v.delay = obj.speed
            if obj.z == 0 then obj.z = 3990 end
        end,
        layout = function(obj, v)
            return {
                { kind = "checkbox", id = "animated", label = "EditObj_Rope.Animated" },
                v.animated and { kind = "number", id = "speed", label = "EditObj_Rope.Speed", min = 0, max = maxInt },
                v.animated and { kind = "number", id = "delay", label = "EditObj_Rope.Delay", min = 0, max = maxInt },
            }
        end,
        changed = function(obj, v, ctx, field)
            if field == "animated" then obj.logic = v.animated and "AniRope" or "DoNothing" end
        end,
        save = function(obj, v)
            obj.speedX = v.animated and v.speed or 0
            obj.speed = v.animated and v.delay or 0
        end,
    },

    togglePeg = {
        title = "EditObj_TogglePeg.WinCaption",
        open = function(obj, v, ctx)
            if obj.z == 0 then obj.z = 2000 end
            pickImageSet(obj, v, ctx, levelInfo(ctx.level).togglePegs)
            readTimes(obj, v, "TogglePeg")
            v.alwaysOn = obj.smarts == 1
        end,
        layout = function(obj, v, ctx)
            local pegs = levelInfo(ctx.level).togglePegs
            local timeOn, timeOff, delay, increment = timeFields("EditObj_TogglePeg")
            return {
                #pegs > 0 and { kind = "imageChoice", id = "imageSet", options = imageOptions(pegs, 0) },
                timeOn, timeOff, delay,
                { kind = "checkbox", id = "alwaysOn", label = "EditObj_TogglePeg.AlwaysOn" },
                increment,
            }
        end,
        changed = applyImageSet,
        save = function(obj, v)
            saveTimes(obj, v, "TogglePeg")
            obj.smarts = v.alwaysOn and 1 or 0
        end,
        next = incrementDelay,
    },

    floorSpike = {
        title = "EditObj_FloorSpike.WinCaption",
        open = function(obj, v, ctx)
            local level = levelInfo(ctx.level)
            if obj.z == 0 then obj.z = 2000 end
            pickImageSet(obj, v, ctx, level.spikes)
            if level.saws then readTimes(obj, v, "SawBlade", "FloorSaw") else readTimes(obj, v, "FloorSpike") end
            v.damage = obj.damage == 0 and 10 or obj.damage
        end,
        layout = function(obj, v, ctx)
            local level = levelInfo(ctx.level)
            local timeOn, timeOff, delay, increment = timeFields("EditObj_FloorSpike")
            return {
                { kind = "imageChoice", id = "imageSet", options = imageOptions(level.spikes, level.saws and 9 or 5) },
                timeOn, timeOff, delay,
                { kind = "number", id = "damage", label = "EditObj_FloorSpike.Damage", min = 0, max = maxInt },
                increment,
            }
        end,
        changed = applyImageSet,
        save = function(obj, v, ctx)
            saveTimes(obj, v, levelInfo(ctx.level).saws and "SawBlade" or "FloorSpike")
            obj.damage = v.damage
        end,
        next = incrementDelay,
    },

    warp = {
        title = "EditObj_Warp.WinCaption",
        open = function(obj, v)
            local known = { GAME_WARP = true, GAME_VERTWARP = true, GAME_BOSSWARP = true }
            if not known[obj.imageSet] then obj.imageSet = "GAME_WARP" end
            if obj.z == 0 then obj.z = 1000 end
            v.imageSet = obj.imageSet
            v.destination = { obj.speedX, obj.speedY }
            v.oneTime = obj.smarts == 0
        end,
        layout = function(obj, v)
            return {
                {
                    kind = "imageChoice", id = "imageSet",
                    options = {
                        { value = "GAME_WARP", label = "EditObj_Warp.Hor", imageSet = "GAME_WARP" },
                        { value = "GAME_VERTWARP", label = "EditObj_Warp.Ver", imageSet = "GAME_VERTWARP" },
                        { value = "GAME_BOSSWARP", label = "EditObj_Warp.Boss", imageSet = "GAME_BOSSWARP" },
                    }
                },
                { kind = "separator" },
                { kind = "point", id = "destination", label = "EditObj_Warp.TeleportDestination" },
                v.imageSet ~= "GAME_BOSSWARP" and
                    { kind = "checkbox", id = "oneTime", label = "EditObj_Warp.OneTime" },
            }
        end,
        changed = function(obj, v, ctx, field)
            if field == "imageSet" then
                obj.logic = v.imageSet == "GAME_BOSSWARP" and "BossWarp" or "SpecialPowerup"
                obj.imageSet = v.imageSet
            elseif field == "destination" then
                obj.speedX, obj.speedY = v.destination[1], v.destination[2]
            end
        end,
        save = function(obj, v)
            if v.imageSet ~= "GAME_BOSSWARP" then obj.smarts = v.oneTime and 0 or 1 end
        end,
    },
}
