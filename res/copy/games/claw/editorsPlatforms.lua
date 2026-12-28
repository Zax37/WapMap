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

    crumblingPeg = {
        title = "EditObj_CrumblingPeg.WinCaption",
        open = function(obj, v, ctx)
            defaultZ(obj, 2000)
            local pegs = levelInfo(ctx.level).crumblingPegs
            if pegs and obj.imageSet ~= pegs[1] and obj.imageSet ~= pegs[2] then obj.imageSet = pegs[1] end
            v.imageSet = obj.imageSet
            v.noRespawn = obj.logic == "CrumblingPegNoRespawn"
        end,
        layout = function(obj, v, ctx)
            local pegs = levelInfo(ctx.level).crumblingPegs
            return {
                pegs and {
                    kind = "imageChoice", id = "imageSet", label = "EditObj_CrumblingPeg.Imageset",
                    options = imageOptions(pegs, 0)
                },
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
            defaultZ(obj, obj.logic == "GroundBlower" and 1 or 2000)
            v.height = obj.maxY == 0 and 450 or obj.maxY
        end,
        layout = function()
            return {
                {
                    kind = "number", id = "height", label = "EditObj_Springboard.JumpHeight", min = 0, max = maxInt,
                    pickHeight = true
                },
            }
        end,
        changed = function(obj, v)
            obj.maxY = v.height == 0 and 450 or v.height
        end,
        save = function() end,
    },
}
