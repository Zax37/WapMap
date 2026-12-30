local function springboardZ(obj) return obj.logic == "GroundBlower" and 1 or 2000 end
local function springboardImage(imageSet) return baseName(imageSet) == "BLOWING1" and 4 or 0 end

return {
    breakPlank = {
        title = "EditObj_BreakPlank.WinCaption",
        open = function(obj, v)
            v.imageSet = obj.imageSet
            v.delay = obj.counter
            v.width = obj.width
        end,
        layout = function(obj, v, ctx)
            return {
                imageSetField(ctx, availableWith(ctx, "breakPlanks", v.imageSet), 0),
                { kind = "number", id = "delay", label = "EditObj_BreakPlank.Delay" },
                { kind = "number", id = "width", label = "EditObj_BreakPlank.Width" },
            }
        end,
        changed = function(obj, v, ctx, field)
            applyImageSet(obj, v, ctx, field)
            if field == "width" then obj.width = v.width end
        end,
        save = function(obj, v)
            obj.counter = v.delay
        end,
    },

    rope = {
        title = "EditObj_Rope.WinCaption",
        open = function(obj, v)
            v.imageSet = obj.imageSet
            v.animated = obj.logic == "AniRope"
            v.speed = obj.speedX == 0 and 3000 or obj.speedX
            v.delay = obj.speed
            if obj.z == 0 then obj.z = 3990 end
        end,
        layout = function(obj, v, ctx)
            return {
                imageSetField(ctx, availableWith(ctx, "ropes", v.imageSet), 0),
                { kind = "checkbox", id = "animated", label = "EditObj_Rope.Animated" },
                v.animated and { kind = "number", id = "speed", label = "EditObj_Rope.Speed", min = 0, max = maxInt },
                v.animated and { kind = "number", id = "delay", label = "EditObj_Rope.Delay", min = 0, max = maxInt },
            }
        end,
        changed = function(obj, v, ctx, field)
            applyImageSet(obj, v, ctx, field)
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
            pickImageSet(obj, v, ctx, available(ctx, "togglePegs"))
            readTimes(obj, v, "TogglePeg")
            v.alwaysOn = obj.smarts == 1
        end,
        layout = function(obj, v, ctx)
            local pegs = availableWith(ctx, "togglePegs", obj.imageSet)
            local timeOn, timeOff, delay, increment = timeFields("EditObj_TogglePeg")
            return {
                #pegs > 0 and { kind = "imageChoice", id = "imageSet", options = imageOptions(pegs, 0, ctx), columns = 6 },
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

    crumblingPeg = {
        title = "EditObj_CrumblingPeg.WinCaption",
        open = function(obj, v, ctx)
            defaultZ(obj, 2000)
            if ctx.isNew and (obj.imageSet == "" or not ctx.hasImageSet(obj.imageSet)) then
                local pegs = available(ctx, "crumblingPegs")
                if #pegs > 1 then obj.imageSet = pegs[1] end
            end
            v.imageSet = obj.imageSet
            v.noRespawn = obj.logic == "CrumblingPegNoRespawn"
        end,
        layout = function(obj, v, ctx)
            local pegs = availableWith(ctx, "crumblingPegs", obj.imageSet)
            return {
                imageSetField(ctx, pegs, 0, "EditObj_CrumblingPeg.Imageset"),
                { kind = "checkbox", id = "noRespawn", label = "EditObj_CrumblingPeg.NoRespawn" },
            }
        end,
        changed = function(obj, v, ctx, field)
            applyImageSet(obj, v, ctx, field)
            if field == "noRespawn" then obj.logic = v.noRespawn and "CrumblingPegNoRespawn" or "CrumblingPeg" end
        end,
        save = function() end,
    },

    springboard = {
        title = "EditObj_Springboard.WinCaption",
        open = function(obj, v)
            defaultZ(obj, springboardZ(obj))
            v.imageSet = obj.imageSet
            v.height = obj.maxY == 0 and 450 or obj.maxY
        end,
        layout = function(obj, v, ctx)
            return {
                imageSetField(ctx, availableWith(ctx, "springboards", obj.imageSet), springboardImage),
                {
                    kind = "number", id = "height", label = "EditObj_Springboard.JumpHeight", min = 0, max = maxInt,
                    pickHeight = true
                },
            }
        end,
        changed = function(obj, v, ctx, field)
            if field == "imageSet" then
                local usualZ = obj.z == springboardZ(obj)
                obj.imageSet = v.imageSet
                obj.logic = logicOf("springboards", v.imageSet) or obj.logic
                if usualZ then obj.z = springboardZ(obj) end
            end
            obj.maxY = v.height == 0 and 450 or v.height
        end,
        save = function() end,
    },
}
