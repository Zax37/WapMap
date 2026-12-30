local checkpoints = {
    { logic = "Checkpoint", imageSet = "GAME_CHECKPOINTFLAG", label = "Checkpoint" },
    { logic = "FirstSuperCheckpoint", imageSet = "GAME_SUPERCHECKPOINT", label = "SuperCheckpoint1" },
    { logic = "SecondSuperCheckpoint", imageSet = "GAME_SUPERCHECKPOINT", label = "SuperCheckpoint2" },
    { logic = "BossStager", imageSet = "GAME_SOUNDICON", label = "BossStager", hidden = true },
}

return {
    warp = {
        title = "EditObj_Warp.WinCaption",
        open = function(obj, v, ctx)
            local known = { GAME_WARP = true, GAME_VERTWARP = true, GAME_BOSSWARP = true }
            if ctx.isNew and not known[obj.imageSet] and (obj.imageSet == "" or not ctx.hasImageSet(obj.imageSet)) then obj.imageSet = "GAME_WARP" end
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

    checkpoint = {
        title = "EditObj_Checkpoint.WinCaption",
        open = function(obj, v) v.kind = obj.logic end,
        layout = function()
            local options = {}
            for i, checkpoint in ipairs(checkpoints) do
                options[i] = {
                    value = checkpoint.logic, label = "EditObj_Checkpoint." .. checkpoint.label,
                    imageSet = checkpoint.imageSet
                }
            end
            return { { kind = "imageChoice", id = "kind", options = options } }
        end,
        changed = function(obj, v)
            for _, checkpoint in ipairs(checkpoints) do
                if checkpoint.logic == v.kind then
                    obj.logic, obj.imageSet = checkpoint.logic, checkpoint.imageSet
                    obj.drawFlags = checkpoint.hidden and flags.draw.noDraw or 0
                end
            end
        end,
        save = function() end,
    },

    crabNest = {
        title = "EditObj_CrabNest.WinCaption",
        open = function(obj, v)
            v.imageSet = obj.imageSet
            v.count = obj.user1 == 0 and 3 or math.max(0, math.min(obj.user1, 9))
            v.area = getMinMax(obj)
            v.items = compactItems(readItems(obj))
            defaultZ(obj, 1)
        end,
        layout = function(obj, v, ctx)
            return {
                otherImageSetField(ctx, "crabNests", v.imageSet),
                { kind = "number", id = "count", label = "EditObj_CrabNest.CrabNum", min = 0, max = 9 },
                {
                    kind = "area", id = "area", label = "EditObj_CrabNest.ActivationArea",
                    invalid = isInvalidArea(v.area, true)
                },
                { kind = "items", id = "items", max = 9, columns = 3, imageSet = crabOf(obj), count = v.count },
            }
        end,
        changed = function(obj, v, ctx, field)
            applyImageSet(obj, v, ctx, field)
            if field == "area" then setMinMax(obj, v.area) end
        end,
        save = function(obj, v)
            writeItems(obj, compactItems(v.items))
            obj.user1 = v.count == 0 and -1 or v.count -- 0 means the default number
            setMinMax(obj, v.area)
        end,
    },
}
