-- Lists of items to choose from; the names of what they do are in the language files under their numbers.
local function itemOptions(ids)
    local options = {}
    for i, id in ipairs(ids) do
        options[i] = { value = id, imageSet = itemImageSet(id), hint = "EditObj_Inventory.E_" .. id }
    end
    return options
end

-- The item from the list with the object's image set.
local function findByImageSet(ids, imageSet)
    for _, id in ipairs(ids) do
        if itemImageSet(id) == imageSet then return id end
    end
end

-- What the object is now: a number from the list, or its image set when the list doesn't have it. Such an object, for example
-- a gem or one with graphics of the map, stays what it is until something else is chosen.
local function readItem(obj, v, ids, ctx)
    v.item = findByImageSet(ids, obj.imageSet)
    if not v.item and ctx.isNew and (obj.imageSet == "" or not ctx.hasImageSet(obj.imageSet)) then
        v.item = ids[1]
        obj.imageSet = itemImageSet(v.item)
    elseif not v.item then
        v.item = obj.imageSet
        v.own = { logic = obj.logic, imageSet = obj.imageSet, smarts = obj.smarts, damage = obj.damage }
    end
end

local function isLevelEnd(imageSet)
    return imageSet == "GAME_MAPPIECE" or baseName(imageSet) == "GEM"
end

-- The options with the object's own look at the end, if it isn't one of them.
local function withOwn(options, v)
    if v.own then
        options[#options + 1] = {
            value = v.own.imageSet, imageSet = v.own.imageSet,
            hint = isLevelEnd(v.own.imageSet) and "EditObj_Inventory.E_31" or v.own.imageSet
        }
    end
    return options
end

local function isOwn(v) return v.own ~= nil and v.item == v.own.imageSet end

-- Gives the object the chosen look and its logic.
local function applyItem(obj, v, logic)
    obj.logic = isOwn(v) and v.own.logic or logic
    obj.imageSet = isOwn(v) and v.own.imageSet or itemImageSet(v.item) or v.item -- food of other levels is told by its image set
end

local treasures = {
    33, 1, 6, 2, 3, 4, 5, 41, 42, 43, 44, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 45, 46, 47, 48, 49, 50, 51, 52
}

local supplies = { 24, 26, 27, 25, 20, 21, 19, 34, 28, 29, 30 }
local supplyLogics = {
    [20] = "AmmoPowerup", [21] = "AmmoPowerup", [19] = "AmmoPowerup", [34] = "SpecialPowerup",
    [28] = "MagicPowerup", [29] = "MagicPowerup", [30] = "MagicPowerup"
}

local extraLife = 55
local powerups = { extraLife, 54, 53, 22, 56, 57, 58, 23 }
local catnips = { [22] = true, [23] = true }
local swords = { [56] = true, [57] = true, [58] = true }

return {
    treasure = {
        title = "EditObj_Treasure.WinCaption",
        open = function(obj, v, ctx)
            defaultZ(obj, 1000)
            readItem(obj, v, treasures, ctx)
            v.glitter = obj.logic == "TreasurePowerup"
        end,
        layout = function(obj, v)
            local options = itemOptions(treasures)
            table.insert(options, 4, { gap = true }) -- the others come in four colours, a row for each kind
            withOwn(options, v)
            return {
                { kind = "imageChoice", id = "item", options = options, columns = 4 },
                { kind = "checkbox", id = "glitter", label = "EditObj_Treasure.AddGlitter" },
            }
        end,
        changed = function(obj, v, ctx, field)
            if field == "item" then
                applyItem(obj, v, obj.logic)
                v.glitter = v.item ~= treasures[1] -- coins don't glitter
                if isOwn(v) then v.glitter = v.own.logic == "TreasurePowerup" end
            end
            obj.logic = v.glitter and "TreasurePowerup" or "GlitterlessPowerup"
        end,
        save = function() end,
    },

    health = {
        title = "EditObj_Health.WinCaption",
        open = function(obj, v, ctx)
            defaultZ(obj, 1000)
            readItem(obj, v, supplies, ctx)
        end,
        layout = function(obj, v, ctx)
            local options = itemOptions(supplies)
            for _, imageSet in ipairs(availableWith(ctx, "food", baseName(obj.imageSet) == "HEALTH" and obj.imageSet or "")) do
                if imageSet ~= "LEVEL_HEALTH" and not isOwn({ item = imageSet, own = v.own }) then
                    options[#options + 1] = {
                        value = imageSet, imageSet = imageSet,
                        hint = string.format("{EditObj_Inventory.E_24} (%s)", originText(ctx, imageSet))
                    }
                end
            end
            return {
                {
                    kind = "imageChoice", id = "item", label = "EditObj_Inventory.Effect",
                    options = withOwn(options, v), columns = 4
                },
            }
        end,
        changed = function(obj, v) applyItem(obj, v, supplyLogics[v.item] or "HealthPowerup") end,
        save = function() end,
    },

    powerup = {
        title = "EditObj_SpecialPowerup.WinCaption",
        open = function(obj, v, ctx)
            defaultZ(obj, 1000)
            readItem(obj, v, powerups, ctx)
            v.time = obj.smarts
            v.dontDisappear = swords[v.item] ~= nil and obj.damage == 1
        end,
        layout = function(obj, v)
            return {
                {
                    kind = "imageChoice", id = "item", label = "EditObj_Inventory.Effect",
                    options = withOwn(itemOptions(powerups), v), columns = 4
                },
                {
                    kind = "number", id = "time", label = "EditObj_SpecialPowerup.Time", min = 0, max = maxInt,
                    enabled = v.item ~= extraLife and not (isOwn(v) and isLevelEnd(v.own.imageSet))
                },
                {
                    kind = "checkbox", id = "dontDisappear", label = "EditObj_SpecialPowerup.DontDisappear",
                    enabled = swords[v.item] ~= nil
                },
            }
        end,
        changed = function(obj, v, ctx, field)
            if field ~= "item" then return end
            applyItem(obj, v, catnips[v.item] and "HealthPowerup" or "SpecialPowerup")
        end,
        save = function(obj, v)
            obj.smarts = v.item ~= extraLife and v.time or 0
            if isOwn(v) then
                obj.damage = v.own.damage
                if isLevelEnd(v.own.imageSet) then obj.smarts = v.own.smarts end
                return
            end
            obj.damage = swords[v.item] and v.dontDisappear and 1 or 0
        end,
    },

    curse = {
        title = "EditObj_Curse.WinCaption",
        open = function(obj, v, ctx)
            defaultZ(obj, 1000)
            for _, name in ipairs({ "FREEZE", "TREASURE", "HEALTH", "LIFE", "AMMO", "MAGIC" }) do
                if obj.imageSet == "GAME_CURSES_" .. name then v.imageSet = obj.imageSet end
            end
            if not v.imageSet and ctx.isNew and (obj.imageSet == "" or not ctx.hasImageSet(obj.imageSet)) then
                v.imageSet = "GAME_CURSES_FREEZE"
                obj.imageSet = v.imageSet
            elseif not v.imageSet then
                v.imageSet = obj.imageSet
                v.own = { imageSet = obj.imageSet }
            end
        end,
        layout = function(obj, v)
            local options = {}
            for i, name in ipairs({ "FREEZE", "TREASURE", "HEALTH", "LIFE", "AMMO", "MAGIC" }) do
                options[i] = {
                    value = "GAME_CURSES_" .. name, imageSet = "GAME_CURSES_" .. name,
                    label = "EditObj_Curse.Curse" .. i - 1, hint = "EditObj_Curse.CurseDesc" .. i - 1
                }
            end
            return { { kind = "imageChoice", id = "imageSet", label = "EditObj_Curse.CurseEffect", options = withOwn(options, v) } }
        end,
        changed = applyImageSet,
        save = function() end,
    },
}
