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
        open = function(obj, v)
            defaultZ(obj, 1000)
            v.item = findByImageSet(treasures, obj.imageSet)
            if not v.item then
                v.item = treasures[1]
                obj.imageSet = itemImageSet(v.item)
            end
            v.glitter = obj.logic == "TreasurePowerup"
        end,
        layout = function()
            local options = itemOptions(treasures)
            table.insert(options, 4, { gap = true }) -- the others come in four colours, a row for each kind
            return {
                { kind = "imageChoice", id = "item", options = options, columns = 4 },
                { kind = "checkbox", id = "glitter", label = "EditObj_Treasure.AddGlitter" },
            }
        end,
        changed = function(obj, v, ctx, field)
            if field == "item" then
                obj.imageSet = itemImageSet(v.item)
                v.glitter = v.item ~= treasures[1] -- coins don't glitter
            end
            obj.logic = v.glitter and "TreasurePowerup" or "GlitterlessPowerup"
        end,
        save = function() end,
    },

    health = {
        title = "EditObj_Health.WinCaption",
        open = function(obj, v)
            defaultZ(obj, 1000)
            v.item = findByImageSet(supplies, obj.imageSet)
            if not v.item then
                v.item = supplies[1]
                obj.logic = "HealthPowerup"
                obj.imageSet = itemImageSet(v.item)
            end
        end,
        layout = function()
            return {
                {
                    kind = "imageChoice", id = "item", label = "EditObj_Inventory.Effect",
                    options = itemOptions(supplies), columns = 4
                },
            }
        end,
        changed = function(obj, v)
            obj.logic = supplyLogics[v.item] or "HealthPowerup"
            obj.imageSet = itemImageSet(v.item)
        end,
        save = function() end,
    },

    powerup = {
        title = "EditObj_SpecialPowerup.WinCaption",
        open = function(obj, v)
            defaultZ(obj, 1000)
            v.item = findByImageSet(powerups, obj.imageSet)
            if not v.item then
                v.item = powerups[1]
                obj.logic = "SpecialPowerup"
                obj.imageSet = itemImageSet(v.item)
            end
            v.time = obj.smarts
            v.dontDisappear = swords[v.item] ~= nil and obj.damage == 1
        end,
        layout = function(obj, v)
            return {
                {
                    kind = "imageChoice", id = "item", label = "EditObj_Inventory.Effect",
                    options = itemOptions(powerups), columns = 4
                },
                {
                    kind = "number", id = "time", label = "EditObj_SpecialPowerup.Time", min = 0, max = maxInt,
                    enabled = v.item ~= extraLife
                },
                {
                    kind = "checkbox", id = "dontDisappear", label = "EditObj_SpecialPowerup.DontDisappear",
                    enabled = swords[v.item] ~= nil
                },
            }
        end,
        changed = function(obj, v, ctx, field)
            if field ~= "item" then return end
            obj.logic = catnips[v.item] and "HealthPowerup" or "SpecialPowerup"
            obj.imageSet = itemImageSet(v.item)
        end,
        save = function(obj, v)
            obj.smarts = v.item ~= extraLife and v.time or 0
            obj.damage = swords[v.item] and v.dontDisappear and 1 or 0
        end,
    },

    curse = {
        title = "EditObj_Curse.WinCaption",
        open = function(obj, v)
            defaultZ(obj, 1000)
            for _, name in ipairs({ "FREEZE", "TREASURE", "HEALTH", "LIFE", "AMMO", "MAGIC" }) do
                if obj.imageSet == "GAME_CURSES_" .. name then v.imageSet = obj.imageSet end
            end
            if not v.imageSet then
                v.imageSet = "GAME_CURSES_FREEZE"
                obj.imageSet = v.imageSet
            end
        end,
        layout = function()
            local options = {}
            for i, name in ipairs({ "FREEZE", "TREASURE", "HEALTH", "LIFE", "AMMO", "MAGIC" }) do
                options[i] = {
                    value = "GAME_CURSES_" .. name, imageSet = "GAME_CURSES_" .. name,
                    label = "EditObj_Curse.Curse" .. i - 1, hint = "EditObj_Curse.CurseDesc" .. i - 1
                }
            end
            return { { kind = "imageChoice", id = "imageSet", label = "EditObj_Curse.CurseEffect", options = options } }
        end,
        changed = applyImageSet,
        save = function() end,
    },
}
