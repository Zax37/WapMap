-- Z coordinate of enemies that have a different one than the rest.
local depths = {
    PunkRat = 3800, Fish = 3899, Aquatis = 3909, RedTail = 3909, Marrow = 3909, HermitCrab = 3914, Omar = 4001,
    Rat = 4005, Seagull = 8500
}

local withoutTreasures = {
    PunkRat = true, Fish = true, Aquatis = true, RedTail = true, Omar = true, Rat = true, Gabriel = true
}

local bosses = {
    Raux = true, Katherine = true, Wolvington = true, Gabriel = true, Marrow = true, Aquatis = true, Omar = true,
    RedTail = true
}

local defaultDamage = { Fish = 10, HermitCrab = 5 }

-- Whether the enemy patrols an area, for those where it can't be changed.
local fixedPatrol = { Seagull = true, Fish = true, HermitCrab = true, PunkRat = false }

local function slotsCount(logic)
    if withoutTreasures[logic] then return 0 end
    return logic == "HermitCrab" and 1 or 9
end

local function visibleItems(obj, v)
    local result = {}
    for i = 1, slotsCount(obj.logic) do result[i] = v.items[i] or 0 end
    return result
end

-- Where the gem of a boss lands, or where a dropped warp leads.
local function hasDestination(obj, v)
    return bosses[obj.logic] or (obj.logic ~= "HermitCrab" and hasItem(visibleItems(obj, v), warpItem))
end

local function usualZ(obj) return depths[obj.logic] or 4010 end

local function update(obj, v)
    if v.usualZ then obj.z = usualZ(obj) end
    if fixedPatrol[obj.logic] ~= nil then v.patrol = fixedPatrol[obj.logic] end
    writeItems(obj, visibleItems(obj, v))
    setMinMax(obj, v.patrol and v.area or { 0, 0, 0, 0 })
end

-- Kinds that share a logic with another one are told by a parameter.
local function isVariant(name)
    return name == "TIGERWHITE" or name == "BOMBERCRAB"
end

local function hasVariant(obj)
    return obj.logic == "TigerGuard" and obj.smarts ~= 0 or obj.logic == "HermitCrab" and obj.user1 ~= 0
end

-- What the object can be, and which of it it is now. An enemy that looks different than all of them is added at the end.
local function enemiesFor(obj, ctx)
    local enemies, current, sameLook = available(ctx, "enemies"), nil, false
    if obj.imageSet ~= "" then useOwnLook(ctx, enemies, obj.imageSet) end
    for i, enemy in ipairs(enemies) do
        if enemy[1] == obj.logic and isVariant(baseName(enemy[2])) == hasVariant(obj) then
            -- A variant can also have the image set of the usual kind, but from the same level.
            local same = enemy[2] == obj.imageSet or
                hasVariant(obj) and splitName(enemy[2]) == splitName(obj.imageSet) and splitName(enemy[2]) ~= nil
            if same or not current then current = i end
            sameLook = sameLook or same
            if same then break end
        end
    end
    if not sameLook and obj.imageSet ~= "" and (ctx.hasImageSet(obj.imageSet) or not current) then
        enemies[#enemies + 1] = { obj.logic, obj.imageSet, obj.smarts, obj.user1 }
        current = #enemies
    end
    return enemies, current
end

local function enemyOptions(enemies, ctx)
    local options, count = {}, {}
    local function nameOf(enemy)
        return "EditObj_Enemy.Logic_" .. enemy[1] .. (isVariant(baseName(enemy[2])) and "2" or "")
    end
    for _, enemy in ipairs(enemies) do count[nameOf(enemy)] = (count[nameOf(enemy)] or 0) + 1 end
    for i, enemy in ipairs(enemies) do
        local name = nameOf(enemy)
        -- The same enemy can look different in other levels.
        options[i] = {
            value = i, imageSet = enemy[2], index = 0,
            hint = count[name] > 1 and string.format("{%s} (%s)", name, originText(ctx, enemy[2]) or enemy[2]) or name,
        }
    end
    return options
end

local behaviours = { "noHit", "safe", "autoHitDamage" }
local behaviourOptions = {
    { value = "normal", label = "EditObj_Enemy.Behaviour_1" },
    { value = "safe", label = "EditObj_Enemy.Behaviour_2" },
    { value = "noHit", label = "EditObj_Enemy.Behaviour_3" },
    { value = "autoHitDamage", label = "EditObj_Enemy.Behaviour_4" },
}

return {
    enemy = {
        title = "EditObj_Enemy.WinCaption",
        open = function(obj, v, ctx)
            v.enemies, v.type = enemiesFor(obj, ctx)
            v.behaviour = "normal"
            for i = #behaviours, 1, -1 do
                if hasFlag(obj.dynamicFlags, flags.dynamic[behaviours[i]]) then v.behaviour = behaviours[i] end
            end
            v.shownBehaviour = v.behaviour
            v.usualZ = obj.z == 0 or obj.z == usualZ(obj)
            v.patrol = obj.user1 == 0
            v.area = getMinMax(obj)
            v.items = compactItems(readItems(obj))
            v.damage = obj.damage
            v.destination = { obj.speedX, obj.speedY }
            v.hadDestination = hasDestination(obj, v)
            update(obj, v)
        end,
        layout = function(obj, v, ctx)
            local slots = slotsCount(obj.logic)
            local boss = bosses[obj.logic]
            local x, y = v.destination[1], v.destination[2]
            return {
                -- The name of the chosen one, or of the one under the cursor, is below them.
                { kind = "imageChoice", id = "type", options = enemyOptions(v.enemies, ctx), columns = 6 },
                { kind = "separator" },
                { kind = "choice", id = "behaviour", label = "EditObj_Enemy.Behaviour", options = behaviourOptions },
                { kind = "separator" },
                {
                    kind = "checkbox", id = "patrol", label = "EditObj_Enemy.Patrol",
                    enabled = fixedPatrol[obj.logic] == nil
                },
                {
                    kind = "area", id = "area", label = "EditObj_Enemy.MoveArea", enabled = v.patrol,
                    invalid = isInvalidArea(v.area, true, true)
                },
                { kind = "button", id = "clear", label = "EditObj_Enemy.Clear", enabled = v.patrol },
                -- These are always there, so that the window doesn't change with every enemy and treasure.
                {
                    kind = "items", id = "items", label = "EditObj_Enemy.Treasures", max = slots > 0 and slots or 9,
                    columns = 3, enabled = slots > 0
                },
                {
                    kind = "number", id = "damage", label = "EditObj_Enemy.Damage",
                    enabled = defaultDamage[obj.logic] and true or false
                },
                {
                    kind = "point", id = "destination", enabled = hasDestination(obj, v) and true or false,
                    label = boss and "EditObj_Enemy.GemDest" or "EditObj_Enemy.WarpDest",
                    invalid = x <= 0 or y <= 0 or x >= ctx.planeWidth or y >= ctx.planeHeight,
                    imageSet = boss and (endsWithMapPiece(ctx.level) and "GAME_MAPPIECE" or "LEVEL_GEM") or "CLAW",
                    frame = boss and -1 or 401,
                },
            }
        end,
        changed = function(obj, v, ctx, field)
            if field == "type" then
                v.otherType = true
                v.usualZ = true
                local hadDamage = defaultDamage[obj.logic]
                local notPatrolling = obj.user1
                setEnemy(obj, v.enemies[v.type])
                if obj.smarts == 1 then obj.user1 = notPatrolling end
                if not hadDamage then v.damage = defaultDamage[obj.logic] or v.damage end
                v.patrol = obj.user1 == 0
            elseif field == "clear" then
                v.area = { 0, 0, 0, 0 }
            end
            update(obj, v)
        end,
        save = function(obj, v)
            local dynamic = flags.dynamic
            -- Combinations that the window doesn't have stay when another one isn't chosen.
            if v.behaviour ~= v.shownBehaviour then
                obj.dynamicFlags = (hasFlag(obj.dynamicFlags, dynamic.alwaysActive) and dynamic.alwaysActive or 0) +
                    (dynamic[v.behaviour] or 0)
            end
            if obj.logic == "Seagull" or obj.logic == "Fish" then
                obj.user1 = 0
            elseif obj.logic ~= "HermitCrab" then
                obj.user1 = v.patrol and 0 or obj.user1 ~= 0 and obj.user1 or 1
            end
            -- The warp only works in the first slot.
            for i = 2, slotsCount(obj.logic) do
                if v.items[i] == warpItem and not hasItem({ v.items[1] }, warpItem) then
                    v.items[1], v.items[i] = v.items[i], v.items[1]
                end
            end
            update(obj, v)
            if defaultDamage[obj.logic] then obj.damage = v.damage elseif v.otherType then obj.damage = 0 end
            if hasDestination(obj, v) then
                obj.speedX, obj.speedY = v.destination[1], v.destination[2]
            elseif v.otherType or v.hadDestination then
                obj.speedX, obj.speedY = 0, 0
            end
        end,
    },
}
