-- Parts shared by the "easy edit" windows of this game.
local items = include("items")
local tile = 32
local warpstone = 20

local fields = {}

function fields.text(key) return "EditObj_Gruntz." .. key end
local text = fields.text

function fields.tileOf(x, y) return math.floor(x / tile), math.floor(y / tile) end
function fields.middle(column, row) return { column * tile + tile / 2, row * tile + tile / 2 } end

-- Objects take the whole tile; the game also reads the tile's position of some of them from speedX and speedY.
function fields.center(obj)
    local place = fields.middle(fields.tileOf(obj.x, obj.y))
    obj.x, obj.y = place[1], place[2]
end
function fields.placeOnTile(obj)
    fields.center(obj)
    obj.speedX, obj.speedY = fields.tileOf(obj.x, obj.y)
end

function fields.findItem(id)
    for _, item in ipairs(items) do
        if item.id == id then return item end
    end
end

-- Images of items to choose from. All pieces of the warpstone have the same number.
function fields.itemChoice(id, label, first, last)
    local options = { { value = 0, hint = text("Nothing") } }
    for _, item in ipairs(items) do
        if item.id >= first and item.id <= last and item.id ~= options[#options].value then
            options[#options + 1] = {
                value = item.id, imageSet = item.imageSet or item.hiddenImage,
                hint = item.id == warpstone and "Warpstone" or item.name
            }
        end
    end
    return { kind = "imageChoice", id = id, label = text(label), options = options }
end

function fields.number(id, label, max, hint)
    return { kind = "number", id = id, label = text(label), hint = hint and text(hint), min = 0, max = max }
end
function fields.time(id, label, hint) return fields.number(id, label, 3600000, hint) end

-- Maps of the game may have a value that isn't on the list.
function fields.choice(id, label, options, current)
    local result, known = {}, false
    for i, option in ipairs(options) do
        result[i] = option
        known = known or option.value == current
    end
    if not known then result[#result + 1] = { value = current, label = tostring(current) } end
    return { kind = "choice", id = id, label = text(label), options = result }
end

-- The direction is only in the name of the image set.
function fields.direction(prefix)
    return {
        kind = "choice", id = "imageSet", label = text("Direction"),
        options = {
            { value = prefix .. "_EAST", icon = "Right", hint = text("Right") },
            { value = prefix .. "_SOUTH", icon = "Down", hint = text("Bottom") },
            { value = prefix .. "_WEST", icon = "Left", hint = text("Left") },
            { value = prefix .. "_NORTH", icon = "Up", hint = text("Top") },
        }
    }
end

fields.teams = {
    { value = 0, label = text("Player") }, { value = 1, label = "{EditObj_Gruntz.Enemy} 1" },
    { value = 2, label = "{EditObj_Gruntz.Enemy} 2" }, { value = 3, label = "{EditObj_Gruntz.Enemy} 3" },
}

-- A window for the listed parameters. Its fields have the same names, and changes go to the object right away, so nothing
-- that wasn't changed is written. `places` are tiles, kept in two parameters each.
function fields.window(title, params, layout, more)
    more = more or {}
    local places = more.places or {}
    local listed = {}
    for _, param in ipairs(params) do listed[param] = true end
    return {
        title = text(title),
        open = function(obj, v, ctx)
            v.original = {}
            for _, param in ipairs(params) do v[param], v.original[param] = obj[param], obj[param] end
            for id, place in pairs(places) do
                local column, row = obj[place[1]], obj[place[2]]
                v.original[id] = column >= 0 and row >= 0
                v[id] = v.original[id] and fields.middle(column, row) or { obj.x, obj.y }
            end
            if more.open then more.open(obj, v, ctx) end
        end,
        layout = layout,
        changed = function(obj, v, ctx, field)
            local place = places[field]
            if listed[field] then obj[field] = v[field]
            elseif place then obj[place[1]], obj[place[2]] = fields.tileOf(v[field][1], v[field][2]) end
            if more.changed then more.changed(obj, v, ctx, field) end
        end,
        moved = more.moved or fields.center,
        save = function() end,
        next = function() end,
    }
end

-- A tile picked on the map; new objects start without one.
function fields.place(obj, id, label, first, second)
    return { kind = "point", id = id, label = text(label), invalid = obj[first] < 0 or obj[second] < 0 }
end

return fields
