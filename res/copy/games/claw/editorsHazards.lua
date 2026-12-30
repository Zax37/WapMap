-- An image with the spikes out.
local function spikeImage(imageSet) return isSaw(imageSet) and 9 or 5 end

return {
    floorSpike = {
        title = "EditObj_FloorSpike.WinCaption",
        open = function(obj, v, ctx)
            if obj.z == 0 then obj.z = 2000 end
            pickImageSet(obj, v, ctx, available(ctx, "spikes"))
            local saw = obj.logic:find("^SawBlade") ~= nil
            v.saw = saw
            if saw then readTimes(obj, v, "SawBlade", "FloorSaw") else readTimes(obj, v, "FloorSpike") end
            v.damage = obj.damage == 0 and 10 or obj.damage
        end,
        layout = function(obj, v, ctx)
            local spikes = availableWith(ctx, "spikes", obj.imageSet)
            local timeOn, timeOff, delay, increment = timeFields("EditObj_FloorSpike")
            return {
                { kind = "imageChoice", id = "imageSet", options = imageOptions(spikes, spikeImage, ctx), columns = 6 },
                timeOn, timeOff, delay,
                { kind = "number", id = "damage", label = "EditObj_FloorSpike.Damage", min = 0, max = maxInt },
                increment,
            }
        end,
        changed = function(obj, v, ctx, field)
            applyImageSet(obj, v, ctx, field)
            if field == "imageSet" then v.saw = isSaw(v.imageSet) end
        end,
        save = function(obj, v, ctx)
            saveTimes(obj, v, v.saw and "SawBlade" or "FloorSpike")
            obj.damage = v.damage
        end,
        next = incrementDelay,
    },

    shake = {
        title = "EditObj_Shake.WinCaption",
        open = function(obj, v) v.area = toList(obj.attackRect) end,
        layout = function(obj, v)
            return {
                { kind = "area", id = "area", label = "EditObj_Shake.ActivationArea", invalid = isInvalidArea(v.area) },
            }
        end,
        changed = function(obj, v) obj.attackRect = toRect(v.area) end,
        save = function() end,
    },

    stalactite = {
        title = "EditObj_Stalactite.WinCaption",
        open = function(obj, v) v.imageSet, v.area = obj.imageSet, toList(obj.userRect1) end,
        layout = function(obj, v, ctx)
            return {
                otherImageSetField(ctx, "stalactites", v.imageSet),
                {
                    kind = "area", id = "area", label = "EditObj_Stalactite.ActivationArea",
                    invalid = isInvalidArea(v.area)
                },
            }
        end,
        changed = function(obj, v, ctx, field)
            applyImageSet(obj, v, ctx, field)
            obj.userRect1 = toRect(v.area)
        end,
        save = function() end,
    },

    laser = {
        title = "EditObj_Laser.WinCaption",
        open = function(obj, v)
            v.imageSet = obj.imageSet
            v.timeOff = obj.counter
            v.damage = obj.damage == 0 and 1 or obj.damage
        end,
        layout = function(obj, v, ctx)
            return {
                otherImageSetField(ctx, "lasers", v.imageSet),
                { kind = "number", id = "timeOff", label = "EditObj_Laser.TimeOff", invalid = v.timeOff < 0 },
                { kind = "number", id = "damage", label = "EditObj_Laser.Damage", invalid = v.damage < 0 },
            }
        end,
        changed = applyImageSet,
        save = function(obj, v)
            obj.counter = v.timeOff
            obj.damage = v.damage
        end,
    },

    lavaHand = {
        title = "EditObj_LavaHand.WinCaption",
        open = function(obj, v)
            v.imageSet = obj.imageSet
            v.area = getMinMax(obj)
            v.delay = math.max(0, obj.speed)
            v.throws = obj.smarts == 0 and 1 or obj.smarts
        end,
        layout = function(obj, v, ctx)
            return {
                otherImageSetField(ctx, "lavaHands", v.imageSet),
                {
                    kind = "area", id = "area", label = "EditObj_LavaHand.ActivationArea",
                    invalid = isInvalidArea(v.area)
                },
                { kind = "number", id = "delay", label = "EditObj_LavaHand.Delay" },
                { kind = "number", id = "throws", label = "EditObj_LavaHand.Throws" },
            }
        end,
        changed = function(obj, v, ctx, field)
            applyImageSet(obj, v, ctx, field)
            if field == "area" then setMinMax(obj, v.area) end
        end,
        save = function(obj, v)
            obj.speed = v.delay
            obj.smarts = v.throws == 0 and 1 or v.throws
        end,
    },

    projectile = include("editorProjectile"),
    cannon = include("editorCannon"),
}
