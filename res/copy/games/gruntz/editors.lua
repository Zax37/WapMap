-- "Easy edit" windows, written from the editor guide on gooroosgruntz.info. How they work: ../claw/editors.lua.
local items = include("items")

local tile = 32
local wand, warpstone, scroll, megaphone = 19, 20, 30, 50
local lastTool, firstToy, lastToy = 22, 23, 32
local toyer = 14

-- Objects take the whole tile; the game also reads the tile's position from speedX and speedY.
function placeOnTile(obj)
    local column, row = math.floor(obj.x / tile), math.floor(obj.y / tile)
    obj.x, obj.y = column * tile + tile / 2, row * tile + tile / 2
    obj.speedX, obj.speedY = column, row
end

local function findItem(id)
    for _, item in ipairs(items) do
        if item.id == id then return item end
    end
end

-- All pieces of the warpstone have the same number.
local function itemChoices(first, last, none)
    local options = { { value = 0, label = none } }
    for _, item in ipairs(items) do
        if item.id >= first and item.id <= last and item.id ~= options[#options].value then
            options[#options + 1] = { value = item.id, label = item.id == warpstone and "Warpstone" or item.name }
        end
    end
    return options
end

local spells = {
    { value = 0, label = "EditObj_Gruntz.RandomSpell" }, { value = 1, label = "Freeze" }, { value = 2, label = "Health" },
    { value = 3, label = "Resurrection" }, { value = 4, label = "Toyz" }, { value = 5, label = "Teleport" },
    { value = 6, label = "Rolling Ballz" },
}

-- Fields that depend on the item: how long it works, its spell or what a megaphone calls for.
local function readItemValues(obj, v)
    local item = findItem(v.id)
    v.time, v.spell, v.order, v.called = 0, 0, 0, 0
    if v.id == wand or v.id == scroll then v.spell = obj.faceDir
    elseif v.id == megaphone then v.order, v.called = obj.score, obj.points
    elseif item and item.timed then v.time = obj.faceDir end
    v.noOrder = v.id == megaphone and v.order == 0 -- maps of the game have such megaphones too
    v.savedId = v.id
end

-- Leaves items that aren't in the list alone; a toy box, for example, uses these parameters in its own way. Maps of the game
-- also have values that the item doesn't use, they're only cleared for another item.
local function saveItemValues(obj, v)
    local item = findItem(v.id)
    if not item then return end
    if v.id == v.savedId then
        if v.id == wand or v.id == scroll then obj.faceDir = v.spell
        elseif v.id == megaphone then obj.score, obj.points = v.order, v.called
        elseif item.timed then obj.faceDir = v.time end
        return
    end
    v.savedId = v.id
    if v.id == wand or v.id == scroll then obj.faceDir = v.spell
    else obj.faceDir = item.timed and v.time or 0 end
    obj.score = v.id == megaphone and v.order or 0
    obj.points = v.id == megaphone and v.called or 0
end

local function addItemFields(fields, v)
    local item = findItem(v.id)
    if v.id == wand or v.id == scroll then
        fields[#fields + 1] = { kind = "choice", id = "spell", label = "EditObj_Gruntz.Spell", options = spells }
    elseif v.id == megaphone then
        fields[#fields + 1] = {
            kind = "number", id = "order", label = "EditObj_Gruntz.Order", hint = "EditObj_Gruntz.OrderHint", min = 0,
            max = 9999, invalid = v.order == 0 and not v.noOrder
        }
        fields[#fields + 1] = {
            kind = "choice", id = "called", label = "EditObj_Gruntz.Called",
            options = itemChoices(1, lastToy, "EditObj_Gruntz.Nothing")
        }
    elseif item and item.timed then
        fields[#fields + 1] = {
            kind = "number", id = "time", label = "EditObj_Gruntz.Time", hint = "EditObj_Gruntz.TimeHint", min = 0,
            max = 600000
        }
    end
    return fields
end

local function place(obj) placeOnTile(obj) end

-- An item lying on the ground is recognized by its image.
local pickup = {
    title = "EditObj_Gruntz.Pickup",
    open = function(obj, v)
        for i, item in ipairs(items) do
            if item.imageSet == obj.imageSet then v.item = i end
        end
        v.item = v.item or 0
        v.id = v.item > 0 and items[v.item].id or 0
        v.known = v.item > 0
        v.original = obj.imageSet
        readItemValues(obj, v)
    end,
    layout = function(obj, v)
        local options = {}
        if not v.known then options[1] = { value = 0, imageSet = v.original, hint = v.original } end
        for i, item in ipairs(items) do
            if item.imageSet then options[#options + 1] = { value = i, imageSet = item.imageSet, hint = item.name } end
        end
        local fields = addItemFields({}, v) -- above the images, which can take most of the screen
        fields[#fields + 1] = { kind = "imageChoice", id = "item", options = options }
        return fields
    end,
    changed = function(obj, v)
        obj.imageSet = v.item > 0 and items[v.item].imageSet or v.original
        v.id = v.item > 0 and items[v.item].id or 0
    end,
    moved = place,
    save = function(obj, v)
        saveItemValues(obj, v)
    end,
    next = function() end,
}

-- An item under a tile, or in the middle of a giant rock.
local function hidden(title, withTile)
    return {
        title = title,
        open = function(obj, v)
            v.id = obj.powerup
            v.tile = obj.smarts
            readItemValues(obj, v)
        end,
        layout = function(obj, v)
            local fields = {
                {
                    kind = "choice", id = "id", label = "EditObj_Gruntz.Item",
                    options = itemChoices(1, 99, "EditObj_Gruntz.Nothing")
                },
            }
            addItemFields(fields, v)
            if withTile then
                fields[#fields + 1] = {
                    kind = "number", id = "tile", label = "EditObj_Gruntz.Tile", hint = "EditObj_Gruntz.TileHint", min = 0,
                    max = 302
                }
            end
            return fields
        end,
        changed = function(obj, v) obj.powerup = v.id end,
        moved = place,
        save = function(obj, v)
            obj.powerup = v.id
            if withTile then obj.smarts = v.tile end
            saveItemValues(obj, v)
        end,
        next = function() end,
    }
end

local behaviours = {
    "Dumb Chaser", "Smart Chaser", "Hit and Runner", "Defender", "Post Guard", "Object Guard", "Bomber", "Brick Layer",
    "Gauntletz Grunt", "Goo Sucker", "Digger", "Time Bomber", "Tool Thief", "Toyer", "Magic Wand Grunt", "Scroll Grunt"
}
local function behaviourChoices(current)
    local options = {}
    for i, name in ipairs(behaviours) do options[i] = { value = i, label = name } end
    if not behaviours[current] then options[#options + 1] = { value = current, label = tostring(current) } end
    return options
end

-- Guards stay in place and don't look around. What they keep in these parameters isn't known for sure, so it's left alone.
local function isGuard(behaviour) return behaviour == 5 or behaviour == 6 end

-- What the grunt has now. It's kept until the user changes its team or behaviour.
local function rememberGrunt(obj, v)
    v.original = {
        team = v.team, behaviour = v.behaviour, points = obj.points, damage = obj.damage, range = obj.direction,
        rect = obj.moveRect
    }
end

local function isSameKind(v) return v.team == v.original.team and v.behaviour == v.original.behaviour end

local teams = {
    { value = 0, label = "EditObj_Gruntz.Player" }, { value = 1, label = "{EditObj_Gruntz.Enemy} 1" },
    { value = 2, label = "{EditObj_Gruntz.Enemy} 2" }, { value = 3, label = "{EditObj_Gruntz.Enemy} 3" },
}

-- Objects that only belong to a team.
local function ofTeam(title)
    return {
        title = title,
        open = function(obj, v) v.team, v.original = obj.smarts, obj.smarts end,
        layout = function(obj, v)
            local options = {}
            for i, team in ipairs(teams) do options[i] = team end
            if not teams[v.original + 1] then
                options[#options + 1] = { value = v.original, label = tostring(v.original) }
            end
            return { { kind = "choice", id = "team", label = "EditObj_Gruntz.Team", options = options } }
        end,
        changed = function(obj, v) obj.smarts = v.team end,
        save = function() end,
        next = function() end,
    }
end

-- The destination is a tile. The third kind makes a way back, whose place and destination are in other parameters.
local teleporter = {
    title = "EditObj_Gruntz.Teleporter",
    open = function(obj, v)
        v.unset = obj.speedX == -1 and obj.speedY == -1 -- a new one
        local x, y = (obj.speedX + 0.5) * tile, (obj.speedY + 0.5) * tile
        if v.unset then x, y = obj.x, obj.y end
        v.destination = { math.floor(x), math.floor(y) }
        v.kind, v.original = obj.smarts, obj.smarts
    end,
    layout = function(obj, v)
        local options = {
            { value = 0, label = "EditObj_Gruntz.AlwaysOpen" }, { value = 1, label = "EditObj_Gruntz.OneUse" },
        }
        if v.original < 0 or v.original > 1 then
            options[#options + 1] = { value = v.original, label = tostring(v.original) }
        end
        return {
            {
                kind = "point", id = "destination", label = "EditObj_Gruntz.Destination",
                invalid = v.unset and obj.speedX == -1 and obj.speedY == -1
            },
            { kind = "choice", id = "kind", label = "EditObj_Gruntz.Works", options = options },
        }
    end,
    changed = function(obj, v, ctx, field)
        if field == "destination" then
            obj.speedX, obj.speedY = math.floor(v.destination[1] / tile), math.floor(v.destination[2] / tile)
        else
            obj.smarts = v.kind
        end
    end,
    save = function() end,
    next = function() end,
}

-- The direction is only in the name of the image set.
local directions = {
    { value = "LEVEL_ROLLINGBALL_EAST", icon = "Right", hint = "EditObj_Gruntz.Right" },
    { value = "LEVEL_ROLLINGBALL_SOUTH", icon = "Down", hint = "EditObj_Gruntz.Bottom" },
    { value = "LEVEL_ROLLINGBALL_WEST", icon = "Left", hint = "EditObj_Gruntz.Left" },
    { value = "LEVEL_ROLLINGBALL_NORTH", icon = "Up", hint = "EditObj_Gruntz.Top" },
}
local rollingBall = {
    title = "EditObj_Gruntz.RollingBall",
    open = function(obj, v) v.direction, v.speed = obj.imageSet, obj.speed end,
    layout = function()
        return {
            { kind = "choice", id = "direction", label = "EditObj_Gruntz.Direction", options = directions },
            {
                kind = "number", id = "speed", label = "EditObj_Gruntz.StepTime", hint = "EditObj_Gruntz.TimeHint", min = 0,
                max = 60000
            },
        }
    end,
    changed = function(obj, v) obj.imageSet = v.direction end,
    save = function(obj, v) obj.speed = v.speed end,
    next = function() end,
}

-- Shown on the map right away.
local function setItems(obj, v)
    obj.powerup = v.tool
    local same, enemy = isSameKind(v), v.team ~= 0
    obj.points = same and v.original.points or enemy and v.behaviour or 0
    obj.damage = enemy and v.behaviour == toyer and v.toy or same and v.original.damage or 0
end

local grunt = {
    title = "EditObj_Gruntz.Grunt",
    open = function(obj, v)
        v.team = obj.smarts
        v.tool = obj.powerup
        v.toy = obj.damage
        v.behaviour = (obj.smarts ~= 0 or obj.points ~= 0) and obj.points or 1
        v.range = obj.direction
        local r = obj.moveRect
        v.left, v.top, v.right, v.bottom = r.x1, r.y1, r.x2, r.y2
        rememberGrunt(obj, v)
    end,
    layout = function(obj, v)
        local fields = {
            {
                kind = "choice", id = "team", label = "EditObj_Gruntz.Team",
                options = teams
            },
            {
                kind = "choice", id = "tool", label = "EditObj_Gruntz.Tool",
                options = itemChoices(1, lastTool, "EditObj_Gruntz.Nothing")
            },
        }
        if v.team == 0 then return fields end
        fields[#fields + 1] = { kind = "separator" }
        fields[#fields + 1] = {
            kind = "choice", id = "behaviour", label = "EditObj_Gruntz.Behaviour", options = behaviourChoices(v.behaviour)
        }
        if v.behaviour == toyer then
            fields[#fields + 1] = {
                kind = "choice", id = "toy", label = "EditObj_Gruntz.Toy",
                options = itemChoices(firstToy, lastToy, "EditObj_Gruntz.Nothing")
            }
        end
        if not isGuard(v.behaviour) then
            local function number(id, label)
                fields[#fields + 1] = { kind = "number", id = id, label = "EditObj_Gruntz." .. label, min = 0, max = 999 }
            end
            number("range", "Range")
            fields[#fields + 1] = { kind = "label", label = "EditObj_Gruntz.Wander" }
            number("left", "Left")
            number("top", "Top")
            number("right", "Right")
            number("bottom", "Bottom")
        end
        return fields
    end,
    changed = function(obj, v)
        obj.smarts = v.team
        if v.team ~= 0 and not isGuard(v.behaviour) then
            obj.direction, obj.moveRect = v.range, { x1 = v.left, y1 = v.top, x2 = v.right, y2 = v.bottom }
        elseif isSameKind(v) then
            obj.direction, obj.moveRect = v.original.range, v.original.rect
        else
            obj.direction, obj.moveRect = 0, { x1 = 0, y1 = 0, x2 = 0, y2 = 0 }
        end
        setItems(obj, v)
    end,
    moved = place,
    save = function(obj, v)
        setItems(obj, v)
        rememberGrunt(obj, v)
    end,
    next = function() end,
}

return {
    pickup = pickup,
    covered = hidden("EditObj_Gruntz.Covered", true),
    giantRock = hidden("EditObj_Gruntz.GiantRock", false),
    grunt = grunt,
    teleporter = teleporter,
    rollingBall = rollingBall,
    creationPoint = ofTeam("EditObj_Gruntz.CreationPoint"),
    flag = ofTeam("EditObj_Gruntz.Flag"),
    exit = ofTeam("EditObj_Gruntz.Exit"),
}
