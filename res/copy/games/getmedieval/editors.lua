-- "Easy edit" windows. How they work: ../claw/editors.lua. The meaning of parameters was found in the maps and the
-- executable of the official demo.
local items = include("items")
local enemies = include("enemies")

local defaultTime = 30000 -- used by chests of the demo

local function find(list, key, value)
    for i, entry in ipairs(list) do
        if entry[key] == value then return entry, i end
    end
end

local function timeField(v)
    return v.timed and {
        kind = "number", id = "time", label = "EditObj_GetMedieval.Time", min = 0, max = 3600000
    }
end

-- The time of an item that already was there stays as it is, also when the item doesn't use it.
local function setItem(v, item)
    v.timed = item ~= nil and item.timed == true
    if v.timed and v.time == 0 then v.time = defaultTime end
end

local function saveTime(obj, v, item)
    if v.timed then obj.smarts = v.time elseif item ~= v.saved then obj.smarts = 0 end
    v.saved = item
end

-- An item on the ground is recognized by its image, the logic is always the same.
local item = {
    title = "EditObj_GetMedieval.Item",
    open = function(obj, v)
        local known = find(items, "imageSet", obj.imageSet)
        v.imageSet, v.original, v.saved = obj.imageSet, obj.imageSet, obj.imageSet
        v.time = obj.smarts
        v.timed = known ~= nil and known.timed == true
    end,
    layout = function(obj, v)
        local options = {}
        if not find(items, "imageSet", v.original) then
            options[1] = { value = v.original, imageSet = v.original, hint = v.original }
        end
        for _, entry in ipairs(items) do
            if entry.image then
                options[#options + 1] = { value = entry.imageSet, imageSet = entry.imageSet, hint = entry.label }
            end
        end
        return { timeField(v), { kind = "imageChoice", id = "imageSet", options = options } }
    end,
    changed = function(obj, v, ctx, field)
        if field == "imageSet" then
            obj.imageSet = v.imageSet
            setItem(v, find(items, "imageSet", v.imageSet))
        end
    end,
    save = function(obj, v) saveTime(obj, v, v.imageSet) end,
    next = function() end,
}

local chest = {
    title = "EditObj_GetMedieval.Chest",
    open = function(obj, v)
        v.item, v.original, v.saved = obj.powerup, obj.powerup, obj.powerup
        v.time = obj.smarts
        local known = find(items, "id", v.item)
        v.timed = known ~= nil and known.timed == true
    end,
    layout = function(obj, v)
        local options = { { value = 0, hint = "EditObj_GetMedieval.Nothing" } }
        for _, entry in ipairs(items) do
            if entry.id then options[#options + 1] = { value = entry.id, imageSet = entry.imageSet, hint = entry.label } end
        end
        if v.original ~= 0 and not find(items, "id", v.original) then
            options[#options + 1] = { value = v.original, hint = tostring(v.original) }
        end
        return {
            { kind = "label", label = "EditObj_GetMedieval.ChestHint" },
            timeField(v),
            { kind = "imageChoice", id = "item", label = "EditObj_GetMedieval.Content", options = options },
        }
    end,
    changed = function(obj, v, ctx, field)
        if field == "item" then
            obj.powerup = v.item
            setItem(v, find(items, "id", v.item))
        end
    end,
    save = function(obj, v) saveTime(obj, v, v.item) end,
    next = function() end,
}

-- A flying curse, the numbers are the same as in chests.
local curse = {
    title = "EditObj_GetMedieval.Curse",
    open = function(obj, v) v.item, v.original, v.time = obj.powerup, obj.powerup, obj.smarts end,
    layout = function(obj, v)
        local options = {}
        for _, entry in ipairs(items) do
            if entry.curse then
                options[#options + 1] = { value = entry.id, imageSet = entry.imageSet, hint = entry.label }
            end
        end
        local known = find(items, "id", v.original)
        if not (known and known.curse) then options[#options + 1] = { value = v.original, hint = tostring(v.original) } end
        return {
            { kind = "number", id = "time", label = "EditObj_GetMedieval.Time", min = 0, max = 3600000 },
            { kind = "imageChoice", id = "item", options = options },
        }
    end,
    save = function(obj, v) obj.powerup, obj.smarts = v.item, v.time end,
    next = function() end,
}

local function enemyChoices(current, key)
    local options = {}
    for _, enemy in ipairs(enemies) do
        if enemy[key] then options[#options + 1] = { value = enemy.logic, label = enemy.name } end
    end
    if not find(enemies, "logic", current) then options[#options + 1] = { value = current, label = current } end
    return options
end

local enemy = {
    title = "EditObj_GetMedieval.Enemy",
    open = function(obj, v) v.enemy = obj.logic end,
    layout = function(obj, v)
        return {
            {
                kind = "choice", id = "enemy", label = "EditObj_GetMedieval.Enemy", options = enemyChoices(v.enemy, "imageSet"),
                hint = "EditObj_GetMedieval.EnemyHint"
            },
        }
    end,
    changed = function(obj, v)
        local known = find(enemies, "logic", v.enemy)
        obj.logic = v.enemy
        if known then obj.imageSet = known.imageSet end
    end,
    save = function() end,
    next = function() end,
}

-- The directions are written in the first user rectangle as zeros and ones. In the maps of the demo they always point away
-- from the wall the spawner stands by.
local spawner = {
    title = "EditObj_GetMedieval.Spawner",
    open = function(obj, v)
        local r = obj.userRect1
        v.enemy, v.original = obj.name, obj.name
        v.left, v.up, v.right, v.down = r.x1 ~= 0, r.y1 ~= 0, r.x2 ~= 0, r.y2 ~= 0
        v.noDirections = not (v.left or v.up or v.right or v.down) -- maps of the game have such spawners too
    end,
    layout = function(obj, v)
        local wrong = not (v.noDirections or v.left or v.up or v.right or v.down)
        local function direction(id, label)
            return { kind = "checkbox", id = id, label = "EditObj_GetMedieval." .. label, invalid = wrong }
        end
        return {
            {
                kind = "choice", id = "enemy", label = "EditObj_GetMedieval.Enemy", options = enemyChoices(v.original, "spawner"),
                hint = "EditObj_GetMedieval.EnemyHint"
            },
            { kind = "label", label = "EditObj_GetMedieval.Directions" },
            direction("left", "Left"), direction("up", "Up"), direction("right", "Right"), direction("down", "Down"),
        }
    end,
    changed = function(obj, v, ctx, field)
        if field == "enemy" then
            local known = find(enemies, "logic", v.enemy)
            obj.name = v.enemy
            if known then obj.imageSet = known.spawner end
        else
            local r = obj.userRect1
            local function flag(value, old) return value and (old ~= 0 and old or 1) or 0 end
            obj.userRect1 = {
                x1 = flag(v.left, r.x1), y1 = flag(v.up, r.y1), x2 = flag(v.right, r.x2), y2 = flag(v.down, r.y2)
            }
        end
    end,
    save = function() end,
    next = function() end,
}

local locks = { [0] = "Unlocked", "BronzeKey", "SilverKey", "GoldKey", "SkeletonKeyOnly", "TriggerOnly" }

local door = {
    title = "EditObj_GetMedieval.Door",
    open = function(obj, v)
        v.vertical = obj.logic == "VertDoor"
        v.lock, v.original = obj.smarts, obj.smarts
    end,
    layout = function(obj, v)
        local options = {}
        for i = 0, #locks do options[i + 1] = { value = i, label = "EditObj_GetMedieval." .. locks[i] } end
        if not locks[v.original] then options[#options + 1] = { value = v.original, label = tostring(v.original) } end
        return {
            {
                kind = "imageChoice", id = "vertical",
                options = {
                    { value = false, imageSet = "GAME_DOORS_HORZDOOR", label = "EditObj_GetMedieval.Horizontal" },
                    { value = true, imageSet = "GAME_DOORS_VERTDOOR", label = "EditObj_GetMedieval.Vertical" },
                }
            },
            { kind = "choice", id = "lock", label = "EditObj_GetMedieval.Opens", options = options },
            { kind = "links", link = "door", incoming = true, label = "EditObj_GetMedieval.OpenedBy", rows = 3 },
            { kind = "links", link = "bossDoor", incoming = true, label = "EditObj_GetMedieval.OpenedByBoss", rows = 1 },
        }
    end,
    changed = function(obj, v, ctx, field)
        if field == "vertical" then
            obj.logic = v.vertical and "VertDoor" or "HorzDoor"
            obj.imageSet = v.vertical and "GAME_DOORS_VERTDOOR" or "GAME_DOORS_HORZDOOR"
        else
            obj.smarts = v.lock
        end
    end,
    save = function() end,
    next = function() end,
}

local doorTrigger = {
    title = "EditObj_GetMedieval.DoorTrigger",
    open = function(obj, v)
        v.new = obj.smarts == -1
    end,
    layout = function(obj, v)
        return {
            {
                kind = "links", link = "door", hint = "EditObj_GetMedieval.DoorHint",
                invalid = v.new and obj.smarts <= 0 -- maps of the game have such triggers too
            },
        }
    end,
    save = function() end,
    next = function() end,
}

local teleporter = {
    title = "EditObj_GetMedieval.Teleporter",
    open = function(obj, v)
        v.destination = { obj.speedX, obj.speedY }
        v.unset = obj.speedX == obj.x and obj.speedY == obj.y and v.destination -- a new one leads to itself
    end,
    layout = function(obj, v)
        return {
            {
                kind = "point", id = "destination", label = "EditObj_GetMedieval.Destination",
                invalid = v.unset and v.destination[1] == v.unset[1] and v.destination[2] == v.unset[2]
            },
        }
    end,
    changed = function(obj, v) obj.speedX, obj.speedY = v.destination[1], v.destination[2] end,
    save = function() end,
    next = function() end,
}

return {
    item = item,
    chest = chest,
    curse = curse,
    enemy = enemy,
    spawner = spawner,
    door = door,
    doorTrigger = doorTrigger,
    teleporter = teleporter,
}
