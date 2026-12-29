-- "Easy edit" windows. How they work: ../claw/editors.lua.
return function(assets)

local flags = include("flags")

local text = function(key) return "EditObj_Lomax." .. key end
local maxParameters = 8
local withButton = { Pots = true, Generator = true, Music = true, Timer = true }

-- Every object can wait until another one brings it to life, and has a place among the layers.
local function openCommon(obj, v)
    v.dormant = flags.has(obj.smarts, flags.dormant)
    v.fromStart = flags.has(obj.smarts, flags.fromStart)
    v.special = flags.has(obj.smarts, flags.special)
    v.zone = flags.get(obj.smarts, flags.zone, 4)
    v.depth = flags.get(obj.smarts, flags.depth, 8)
    v.link = obj.powerup
end

local function saveCommon(obj, v)
    local value = obj.smarts
    value = flags.set(value, flags.dormant, v.dormant)
    value = flags.set(value, flags.fromStart, v.fromStart)
    value = flags.set(value, flags.special, v.special)
    value = flags.put(value, flags.zone, 4, v.zone)
    value = flags.put(value, flags.depth, 8, v.depth)
    obj.smarts = value
    obj.powerup = v.link
end

local zones = {}
for i = 0, 3 do zones[i + 1] = { value = i, label = text("Zone" .. i) } end

local function common(fields)
    fields[#fields + 1] = { kind = "separator" }
    fields[#fields + 1] = { kind = "checkbox", id = "dormant", label = text("Dormant"), hint = text("DormantHint") }
    fields[#fields + 1] = { kind = "checkbox", id = "fromStart", label = text("FromStart") }
    fields[#fields + 1] = {
        kind = "choice", id = "zone", label = text("Zone"), options = zones, hint = text("ZoneHint")
    }
    fields[#fields + 1] = {
        kind = "number", id = "depth", label = text("Depth"), min = 0, max = 7, hint = text("DepthHint")
    }
    fields[#fields + 1] = {
        kind = "number", id = "link", label = text("Link"), min = 0, max = 2147483647, hint = text("LinkHint")
    }
    return fields
end

local function editor(title, open, layout, save)
    return {
        title = title,
        open = function(obj, v)
            openCommon(obj, v)
            open(obj, v)
        end,
        layout = function(obj, v, ctx) return common(layout(obj, v, ctx)) end,
        -- The arrow to the linked object follows right away.
        changed = function(obj, v, ctx, field)
            if field == "link" then obj.powerup = v.link end
        end,
        save = function(obj, v)
            saveCommon(obj, v)
            save(obj, v)
        end,
        next = function() end,
    }
end

local contents = {
    { value = 0, label = text("Helmet") }, { value = 1, label = text("Life") }, { value = 2, label = text("Dig") },
    { value = 3, label = text("Build") }, { value = 4, label = text("Fire") }, { value = 5, label = text("Hook") },
    { value = 6, label = text("Fly") }, { value = 7, label = text("Bomb") },
}
for coins = 1, 8 do
    contents[#contents + 1] = { value = -coins, label = "{EditObj_Lomax.Coins}: " .. coins }
end

local function withCurrent(options, value)
    local result = {}
    for i, option in ipairs(options) do
        if option.value == value then return options end
        result[i] = option
    end
    result[#result + 1] = { value = value, label = tostring(value) }
    return result
end

local pot = editor(text("Pot"), function(obj, v)
    v.holds = obj.user1
end, function(obj, v)
    return {
        { kind = "choice", id = "holds", label = text("Holds"), options = withCurrent(contents, obj.user1) },
        { kind = "checkbox", id = "special", label = text("OnlyIfLost"), hint = text("OnlyIfLostHint") },
    }
end, function(obj, v)
    obj.user1 = v.holds
end)

local waker = editor(text("Waker"), function(obj, v)
    v.reach = obj.user1
end, function()
    return {
        {
            kind = "number", id = "reach", label = text("Reach"), min = 0, max = 100000, hint = text("ReachHint"),
            pickHeight = true
        },
        { kind = "checkbox", id = "special", label = text("Again") },
    }
end, function(obj, v)
    obj.user1 = v.reach
end)
local wakerChanged = waker.changed
waker.changed = function(obj, v, ctx, field)
    if field == "reach" then obj.user1 = v.reach end
    wakerChanged(obj, v, ctx, field)
end

local timer = editor(text("Timer"), function(obj, v)
    v.seconds = obj.user1
end, function()
    return { { kind = "number", id = "seconds", label = text("Seconds"), min = 0, max = 5999 } }
end, function(obj, v)
    obj.user1 = v.seconds
end)

local music = editor(text("Music"), function(obj, v)
    v.song = obj.user1
end, function()
    return { { kind = "number", id = "song", label = text("Song"), min = 0, max = 255 } }
end, function(obj, v)
    obj.user1 = v.song
end)

-- What the numbers of other kinds mean differs, so they are only numbered.
local function countParameters(obj, v)
    v.count = math.min(assets.counts[obj.logic] or maxParameters, maxParameters)
    for i = 1, maxParameters do
        v["parameter" .. i] = obj["user" .. i]
        if v["parameter" .. i] ~= 0 then v.count = math.max(v.count, i) end
    end
end

-- All kinds that the map can have and that don't have a button of their own.
local function kindField(ctx)
    local options = {}
    for _, kind in ipairs(ctx.logics()) do
        if not withButton[kind] then
            local picture = assets.picture(kind, ctx)
            options[#options + 1] = { value = kind, imageSet = picture.imageSet, index = picture.frame - 1, hint = kind }
        end
    end
    if #options == 0 then return { kind = "text", id = "kind", label = text("Kind") } end -- the files aren't there
    return { kind = "imageChoice", id = "kind", options = options }
end

local object = editor(text("Object"), function(obj, v)
    v.new, v.kind = obj.logic == "", obj.logic
    countParameters(obj, v)
end, function(obj, v, ctx)
    local fields = {}
    if v.new then
        fields[1] = kindField(ctx)
        fields[1].invalid = v.kind == ""
        if v.kind == "" then return fields end
    end
    fields[#fields + 1] = { kind = "label", label = obj.logic }
    for i = 1, v.count do
        fields[#fields + 1] = {
            kind = "number", id = "parameter" .. i, label = "{EditObj_Lomax.Parameter} " .. i, sameRow = i % 2 == 0
        }
    end
    fields[#fields + 1] = { kind = "checkbox", id = "special", label = text("Special"), hint = text("SpecialHint") }
    return fields
end, function(obj, v)
    for i = 1, v.count do obj["user" .. i] = v["parameter" .. i] end
end)

local objectChanged = object.changed
object.changed = function(obj, v, ctx, field)
    if field == "kind" then
        obj.logic = v.kind
        countParameters(obj, v)
    end
    objectChanged(obj, v, ctx, field)
end

return { pot = pot, waker = waker, timer = timer, music = music, object = object }

end
