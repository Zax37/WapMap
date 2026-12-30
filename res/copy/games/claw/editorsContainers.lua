-- Crates and statues share most of their window.
local containerLogics = {
    crate = { behind = "BehindCrate", front = "FrontCrate" },
    crateStack = { behind = "BackStackedCrates", front = "FrontStackedCrates" },
    statue = { behind = "BehindStatue", front = "FrontStatue" },
}

local function readDurability(obj)
    return obj.health <= 1 and 1 or obj.health < 999 and 2 or 999
end

local function durabilityField(enabled)
    return {
        kind = "choice", id = "durability", label = "EditObj_Container.Durability", enabled = enabled,
        options = {
            { value = 1, label = "EditObj_Container.Dur_1" },
            { value = 2, label = "EditObj_Container.Dur_2" },
            { value = 999, label = "EditObj_Container.Dur_3" },
        }
    }
end

local function alignmentField()
    return {
        kind = "choice", id = "alignment", label = "Z_Coord.Label",
        options = {
            { value = "behind", label = "Z_Coord.Behind" },
            { value = "front", label = "Z_Coord.Front" },
            { value = "custom", label = "Z_Coord.Custom" },
        }
    }
end

local function customZField(v)
    return { kind = "number", id = "customZ", enabled = v.alignment == "custom" }
end

-- The side the object is on; with a custom Z it depends on the coordinate.
local function side(obj, v)
    if v.alignment ~= "custom" then return v.alignment end
    return obj.z < 4000 and "behind" or "front"
end

local crateDepths = { BehindCrate = 1100, FrontCrate = 5000, BackStackedCrates = 1000, FrontStackedCrates = 5000 }

-- Crates of some levels don't form stacks.
local function isStackable(obj, ctx)
    local name = baseName(obj.imageSet)
    if name == "CRATES" then return true end
    if name == "BREAKJEM" or name == "STATUE" then return false end
    return ctx.level ~= 11 and ctx.level ~= 14
end

local function isStacked(obj, v, ctx)
    if not isStackable(obj, ctx) then return false end
    return (v.items[2] or 0) ~= 0 or (v.items[1] or 0) == 0 or v.items[1] == warpItem
end

local function updateLogic(obj, v, ctx)
    obj.logic = containerLogics[isStacked(obj, v, ctx) and "crateStack" or "crate"][side(obj, v)]
end

-- Moves the items above the first crate down, so that there are no gaps.
local function compactStack(items)
    local first = items[1] or 0
    items[1] = 0
    items = compactItems(items)
    for i = 9, 2, -1 do items[i] = items[i - 1] end
    items[1] = first
    return items
end

local crate = {
    title = "EditObj_Crate.WinCaption",
    open = function(obj, v, ctx)
        v.durability = readDurability(obj)
        defaultZ(obj, crateDepths[obj.logic])
        v.alignment = "custom"
        if obj.z == crateDepths[obj.logic] then v.alignment = obj.logic:sub(1, 1) == "B" and "behind" or "front" end
        v.customZ = obj.z
        v.imageSet = obj.imageSet
        v.randomCount = isStackable(obj, ctx)
        v.special = false
        v.destination = { obj.speedX, obj.speedY }
        if obj.powerup == 0 and not obj.logic:find("Stacked", 1, true) then obj.powerup = 33 end
        v.items = compactStack(readItems(obj))
        if not isStackable(obj, ctx) then v.items = { v.items[1] } end
        updateLogic(obj, v, ctx)
    end,
    layout = function(obj, v, ctx)
        local used = 1
        for i = 2, 9 do
            if (v.items[i] or 0) ~= 0 then used = i end
        end
        local slots = isStackable(obj, ctx) and math.min(used + 1, 9) or 1
        return {
            imageSetField(ctx, availableWith(ctx, "crates", obj.imageSet), 0),
            durabilityField(not isStacked(obj, v, ctx)),
            alignmentField(),
            customZField(v),
            { kind = "separator" },
            { kind = "checkbox", id = "special", label = "EditObj_Container.IncludeSpecials" },
            {
                kind = "checkbox", id = "randomCount", label = "EditObj_Container.RandomItemCount",
                enabled = isStackable(obj, ctx)
            },
            { kind = "button", id = "randomize", label = "EditObj_Container.Randomize", sameRow = true },
            { kind = "separator" },
            -- Always there, with all slots, so that random items don't move anything.
            {
                kind = "point", id = "destination", label = "EditObj_Container.WarpDest",
                enabled = hasItem(v.items, warpItem)
            },
            {
                kind = "items", id = "items", label = "EditObj_Container.Treasures", max = isStackable(obj, ctx) and 9 or 1,
                columns = 1, upwards = true, -- a stack
                imageSet = isStackable(obj, ctx) and obj.imageSet or nil, count = slots
            },
        }
    end,
    changed = function(obj, v, ctx, field)
        if field == "durability" then
            obj.health = v.durability
        elseif field == "destination" then
            obj.speedX, obj.speedY = v.destination[1], v.destination[2]
        elseif field == "customZ" then
            obj.z = v.customZ
            updateLogic(obj, v, ctx)
        elseif field == "alignment" then
            updateLogic(obj, v, ctx)
            obj.z = v.alignment == "custom" and v.customZ or crateDepths[obj.logic]
        elseif field == "items" or field == "randomize" or field == "imageSet" then
            obj.imageSet = v.imageSet
            if field == "randomize" then
                local count = 0
                for i = 1, 9 do
                    if (v.items[i] or 0) ~= 0 then count = count + 1 end
                end
                if v.randomCount then count = math.random(1, 9) end
                v.items = {}
                for i = 1, isStackable(obj, ctx) and math.max(count, 1) or 1 do v.items[i] = randomItem(v.special) end
            end
            if isStackable(obj, ctx) then
                v.items = compactStack(v.items)
                writeItems(obj, v.items)
            else
                v.items = { orDefault(v.items[1] or 0, 33) } -- a crate can't be empty
                writeItems(obj, v.items)
            end
            updateLogic(obj, v, ctx)
            if field ~= "randomize" and v.alignment ~= "custom" then obj.z = crateDepths[obj.logic] end
            if isStacked(obj, v, ctx) then v.durability = 1 end
        end
    end,
    save = function(obj, v, ctx)
        if isStacked(obj, v, ctx) then obj.health = 0 end
    end,
}

local statue = {
    title = "EditObj_Statue.WinCaption",
    open = function(obj, v)
        v.imageSet = obj.imageSet
        v.durability = readDurability(obj)
        local front = obj.logic:sub(1, 1) == "F"
        defaultZ(obj, front and 5000 or 1100)
        v.alignment = "custom"
        if front == (obj.z >= 4000) then v.alignment = front and "front" or "behind" end
        v.customZ = obj.z
        v.randomCount = true
        v.special = false
        v.items = readItems(obj)
    end,
    layout = function(obj, v, ctx)
        return {
            imageSetField(ctx, availableWith(ctx, "statues", v.imageSet), 0),
            durabilityField(true),
            alignmentField(),
            customZField(v),
            { kind = "separator" },
            {
                kind = "items", id = "items", label = "EditObj_Container.Treasures", max = 9, columns = 3,
                unusable = { warpItem }
            },
            { kind = "separator" },
            { kind = "checkbox", id = "special", label = "EditObj_Container.IncludeSpecials" },
            { kind = "checkbox", id = "randomCount", label = "EditObj_Container.RandomItemCount" },
            { kind = "button", id = "randomize", label = "EditObj_Container.Randomize" },
        }
    end,
    changed = function(obj, v, ctx, field)
        if field == "durability" then
            obj.health = v.durability
        elseif field == "alignment" or field == "customZ" then
            if v.alignment == "custom" then
                obj.z = field == "customZ" and v.customZ == 0 and 1100 or v.customZ
            else
                obj.z = v.alignment == "behind" and 1010 or 5000
            end
            obj.logic = containerLogics.statue[side(obj, v)]
        elseif field == "imageSet" then
            obj.imageSet = v.imageSet
        elseif field == "randomize" then
            for i = 1, 9 do
                local fill = (v.items[i] or 0) ~= 0
                if v.randomCount then fill = math.random(1, 2) == 1 end
                v.items[i] = fill and randomItem(v.special) or 0
            end
            writeItems(obj, v.items)
        elseif field == "items" then
            writeItems(obj, v.items)
        end
    end,
    save = function(obj, v) writeItems(obj, v.items) end,
}

return { crate = crate, statue = statue }
