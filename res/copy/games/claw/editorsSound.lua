local voicesOf = include("sounds")

local sizes = { "Tiny", "Small", "", "Big", "Huge", "Wide", "Tall" }

local emptyArea = { 0, 0, 0, 0 }
local areaFields = { global = true, useArea1 = true, useArea2 = true, area1 = true, area2 = true }

local function isComplete(area)
    return area[1] ~= 0 and area[2] ~= 0 and area[3] ~= 0 and area[4] ~= 0
end

return {
    soundTrigger = {
        title = "EditObj_Dialog.WinCaption",
        open = function(obj, v, ctx)
            local voices = voicesOf(ctx.level)
            v.other, v.hadSound = obj.anim, not ctx.isNew and obj.anim or nil
            if obj.anim == "" and ctx.isNew then
                obj.anim = voices[1]
                v.useOther = false
            else
                v.useOther = not contains(voices, obj.anim) or not ctx.hasSound(obj.anim)
            end
            v.voice = v.useOther and voices[1] or obj.anim
            v.dialog = obj.logic:find("Dialog", 1, true) ~= nil
            v.size = 3
            for i, size in ipairs(sizes) do
                if size ~= "" and obj.logic:find(size, 1, true) then v.size = i end
            end
            v.activation = v.dialog and "once" or obj.smarts > 0 and "times" or obj.smarts == 0 and "once" or "always"
            v.times = obj.smarts > 0 and obj.smarts or 1
        end,
        layout = function(obj, v, ctx)
            local voices, areas = {}, {}
            for i, name in ipairs(voicesOf(ctx.level)) do
                voices[i] = { value = name, label = "Dialog_Translations." .. name }
            end
            for i in ipairs(sizes) do areas[i] = { value = i, label = "EditObj_Dialog.FirstRect" .. i } end
            return {
                {
                    kind = "choice", id = "useOther",
                    options = {
                        { value = false, label = "EditObj_Dialog.VerseStandard" },
                        { value = true, label = "EditObj_Dialog.VerseOther" },
                    }
                },
                { kind = "choice", id = "voice", options = voices, enabled = not v.useOther },
                { kind = "sound", id = "other", enabled = v.useOther, invalid = v.other ~= v.hadSound and not ctx.hasSound(v.other) },
                { kind = "separator" },
                { kind = "checkbox", id = "dialog", label = "EditObj_Dialog.ShowExclamation" },
                {
                    kind = "choice", id = "activation", label = "EditObj_Dialog.ActivationPolicy",
                    enabled = not v.dialog,
                    options = {
                        { value = "always", label = "EditObj_Dialog.ActivationPolicy1" },
                        { value = "once", label = "EditObj_Dialog.ActivationPolicy2" },
                        { value = "times", label = "EditObj_Dialog.ActivationPolicy3" },
                    }
                },
                { kind = "number", id = "times", min = 1, max = maxInt, enabled = v.activation == "times" },
                { kind = "choice", id = "size", label = "EditObj_Dialog.FR_Size", options = areas },
            }
        end,
        changed = function(obj, v, ctx, field)
            if field == "useOther" and not v.useOther and contains(voicesOf(ctx.level), v.other) then
                v.voice = v.other
            end
            if field == "useOther" or field == "voice" or field == "other" then
                if not v.useOther then
                    obj.anim = v.voice
                elseif v.other == v.hadSound or ctx.hasSound(v.other) then
                    obj.anim = v.other
                end
            elseif field == "size" or field == "dialog" then
                if v.dialog then v.activation = "once" end
                obj.logic = (v.dialog and "ClawDialog" or "") .. sizes[v.size] .. "SoundTrigger"
            end
        end,
        save = function(obj, v)
            obj.smarts = v.activation == "always" and -1 or v.activation == "once" and 0 or v.times
        end,
    },

    ambient = {
        title = "EditObj_Ambient.WinCaption",
        open = function(obj, v, ctx)
            v.volume = obj.damage == 0 and 100 or obj.damage
            if obj.anim == "" and ctx.isNew then obj.anim = ctx.firstSound end
            v.sound, v.hadSound = obj.anim, not ctx.isNew and obj.anim or nil
            v.area1, v.area2 = getMinMax(obj), toList(obj.attackRect)
            v.useArea1, v.useArea2 = isComplete(v.area1), isComplete(v.area2)
            v.global = (obj.logic == "GlobalAmbientSound" or obj.logic == "AmbientSound") and
                not v.useArea1 and not v.useArea2
            local times = obj.moveRect
            v.minOn, v.minOff, v.maxOn, v.maxOff = times.x1, times.y1, times.x2, times.y2
            v.interval = isComplete(toList(times))
        end,
        layout = function(obj, v, ctx)
            local on = v.minOn < 0 or v.maxOn <= v.minOn
            local off = v.minOff < 0 or v.maxOff <= v.minOff
            local function timeField(id, label, invalid)
                return {
                    kind = "number", id = id, label = "EditObj_Ambient." .. label, enabled = v.interval, invalid = invalid
                }
            end
            return {
                { kind = "sound", id = "sound", invalid = v.sound ~= v.hadSound and not ctx.hasSound(v.sound) },
                { kind = "number", id = "volume", label = "EditObj_Ambient.Volume" },
                { kind = "separator" },
                {
                    kind = "choice", id = "global", label = "EditObj_Ambient.AreaType",
                    options = {
                        { value = true, label = "EditObj_Ambient.AreaGlobal" },
                        { value = false, label = "EditObj_Ambient.AreaSpecified" },
                    }
                },
                { kind = "checkbox", id = "useArea1", label = "EditObj_Ambient.SpecifyArea", enabled = not v.global },
                {
                    kind = "area", id = "area1", enabled = not v.global and v.useArea1,
                    invalid = isInvalidArea(v.area1)
                },
                {
                    kind = "checkbox", id = "useArea2", label = "EditObj_Ambient.SecondArea",
                    enabled = not v.global and v.useArea1
                },
                {
                    kind = "area", id = "area2", enabled = not v.global and v.useArea1 and v.useArea2,
                    invalid = isInvalidArea(v.area2)
                },
                { kind = "separator" },
                {
                    kind = "choice", id = "interval", label = "EditObj_Ambient.PlayPolicy",
                    options = {
                        { value = false, label = "EditObj_Ambient.PlayLoop" },
                        { value = true, label = "EditObj_Ambient.PlayInterval" },
                    }
                },
                { kind = "label", label = "EditObj_Ambient.TimeOn" },
                timeField("minOn", "TimeMin", on),
                timeField("maxOn", "TimeMax", on),
                { kind = "label", label = "EditObj_Ambient.TimeOff" },
                timeField("minOff", "TimeMin", off),
                timeField("maxOff", "TimeMax", off),
            }
        end,
        changed = function(obj, v, ctx, field)
            if field == "sound" then
                if v.sound == v.hadSound or ctx.hasSound(v.sound) then obj.anim = v.sound end
            elseif field == "volume" then
                obj.damage = v.volume
            elseif field == "interval" then
                obj.moveRect = v.interval and { x1 = v.minOn, y1 = v.minOff, x2 = v.maxOn, y2 = v.maxOff } or
                    toRect(emptyArea)
            elseif areaFields[field] then
                local first = not v.global and v.useArea1
                if v.global then
                    obj.logic = "GlobalAmbientSound"
                else
                    obj.logic = first and not isInvalidArea(v.area1) and "AmbientSound" or "SpotAmbientSound"
                end
                setMinMax(obj, first and v.area1 or emptyArea)
                obj.attackRect = toRect(first and v.useArea2 and v.area2 or emptyArea)
            end
        end,
        save = function(obj, v)
            if v.interval then obj.moveRect = { x1 = v.minOn, y1 = v.minOff, x2 = v.maxOn, y2 = v.maxOff } end
        end,
    },
}
