-- "Easy edit" windows, written from the editor guide on gooroosgruntz.info. How they work: ../claw/editors.lua.
local items = include("items")

local fields = include("fields")
local findItem, itemChoice, placeOnTile = fields.findItem, fields.itemChoice, fields.placeOnTile

local wand, scroll, megaphone = 19, 30, 50
local lastTool, firstToy, lastToy = 22, 23, 32
local toyer, objectGuard = 14, 6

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

local function addItemFields(list, v)
    local item = findItem(v.id)
    if v.id == wand or v.id == scroll then
        list[#list + 1] = { kind = "choice", id = "spell", label = "EditObj_Gruntz.Spell", options = spells }
    elseif v.id == megaphone then
        list[#list + 1] = {
            kind = "number", id = "order", label = "EditObj_Gruntz.Order", hint = "EditObj_Gruntz.OrderHint", min = 0,
            max = 9999, invalid = v.order == 0 and not v.noOrder
        }
        list[#list + 1] = itemChoice("called", "Called", 1, lastToy)
    elseif item and item.timed then
        list[#list + 1] = {
            kind = "number", id = "time", label = "EditObj_Gruntz.Time", hint = "EditObj_Gruntz.TimeHint", min = 0,
            max = 1200000
        }
    end
    return list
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
        v.back = obj.damage
        readItemValues(obj, v)
    end,
    layout = function(obj, v)
        local options = {}
        if not v.known then options[1] = { value = 0, imageSet = v.original, hint = v.original } end
        for i, item in ipairs(items) do
            if item.imageSet then options[#options + 1] = { value = i, imageSet = item.imageSet, hint = item.name } end
        end
        local list = addItemFields({}, v) -- above the images, which can take most of the screen
        list[#list + 1] = fields.time("back", "ReturnTime", "ReturnTimeHint")
        list[#list + 1] = { kind = "imageChoice", id = "item", options = options }
        return list
    end,
    changed = function(obj, v)
        obj.imageSet = v.item > 0 and items[v.item].imageSet or v.original
        v.id = v.item > 0 and items[v.item].id or 0
    end,
    moved = place,
    save = function(obj, v)
        obj.damage = v.back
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
            v.textID = v.id == 0 and obj.points or 0
        end,
        layout = function(obj, v)
            local list = addItemFields({}, v)
            if withTile then
                if v.id == 0 then list[#list + 1] = fields.number("textID", "TextID", 65535, "HiddenTextHint") end
                local shown = fields.number("tile", "Tile", 65535, "TileHint")
                shown.pickTile = true
                list[#list + 1] = shown
            end
            list[#list + 1] = itemChoice("id", "Item", 1, 99)
            return list
        end,
        changed = function(obj, v) obj.powerup = v.id end,
        moved = place,
        save = function(obj, v)
            obj.powerup = v.id
            if withTile then obj.smarts = v.tile end
            local emptied = v.id == 0 and v.savedId ~= 0
            saveItemValues(obj, v)
            if emptied then obj.score, obj.faceDir, v.savedId = 0, 0, 0 end
            if v.id == 0 and (withTile or emptied) then obj.points = v.textID end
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
local function isGuard(behaviour) return behaviour == 5 or behaviour == objectGuard end

-- What the grunt has now. It's kept until the user changes its team or behaviour.
local function rememberGrunt(obj, v)
    v.original = {
        team = v.team, behaviour = v.behaviour, points = obj.points, damage = obj.damage, range = obj.direction,
        rect = obj.moveRect, minX = obj.minX, maxX = obj.maxX
    }
end

local function isSameKind(v) return v.team == v.original.team and v.behaviour == v.original.behaviour end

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
        v.guarded = fields.middle(obj.minX, obj.maxX)
        rememberGrunt(obj, v)
    end,
    layout = function(obj, v)
        local list = {
            {
                kind = "choice", id = "team", label = "EditObj_Gruntz.Team",
                options = fields.teams
            },
            itemChoice("tool", "Tool", 1, lastTool),
        }
        if v.team == 0 then return list end
        list[#list + 1] = { kind = "separator" }
        list[#list + 1] = {
            kind = "choice", id = "behaviour", label = "EditObj_Gruntz.Behaviour", options = behaviourChoices(v.behaviour)
        }
        if v.behaviour == toyer then
            list[#list + 1] = itemChoice("toy", "Toy", firstToy, lastToy)
        end
        if v.behaviour == objectGuard then
            list[#list + 1] = {
                kind = "point", id = "guarded", label = "EditObj_Gruntz.Guarded", hint = "EditObj_Gruntz.GuardedHint"
            }
        end
        if not isGuard(v.behaviour) then
            local function number(id, label)
                list[#list + 1] = { kind = "number", id = id, label = "EditObj_Gruntz." .. label, min = 0, max = 999 }
            end
            number("range", "Range")
            list[#list + 1] = { kind = "label", label = "EditObj_Gruntz.Wander" }
            number("left", "Left")
            number("top", "Top")
            number("right", "Right")
            number("bottom", "Bottom")
        end
        return list
    end,
    changed = function(obj, v, ctx, field)
        obj.smarts = v.team
        if v.team ~= 0 and v.behaviour == objectGuard then
            if field == "guarded" then
                obj.minX, obj.maxX = fields.tileOf(v.guarded[1], v.guarded[2])
            elseif obj.minX == 0 and obj.maxX == 0 and not isSameKind(v) then -- until another one is picked
                obj.minX, obj.maxX = fields.tileOf(obj.x, obj.y)
                v.guarded = fields.middle(obj.minX, obj.maxX)
            end
        elseif isSameKind(v) then
            obj.minX, obj.maxX = v.original.minX, v.original.maxX
        elseif v.original.behaviour == objectGuard then
            obj.minX, obj.maxX = 0, 0
        end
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

local editors = {
    pickup = pickup,
    covered = hidden("EditObj_Gruntz.Covered", true),
    giantRock = hidden("EditObj_Gruntz.GiantRock", false),
    grunt = grunt,
}
for _, name in ipairs({ "editorsTriggers", "editorsHazards", "editorsOther" }) do
    for id, editor in pairs(include(name)) do editors[id] = editor end
end
return editors
