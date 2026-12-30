-- "Easy edit" windows. How they work: ../claw/editors.lua.
return function(assets)

local flags = include("flags")
local kinds = include("kinds")

local text = function(key) return "EditObj_Lomax." .. key end
local maxParameters = 8

-- Every object can wait until another one brings it to life, and has a place among the layers.
local function openCommon(obj, v)
    -- Made at the start the object doesn't wait, whatever else is set. With both it doesn't come back by itself.
    local dormant, fromStart = flags.has(obj.smarts, flags.dormant), flags.has(obj.smarts, flags.fromStart)
    v.appears = dormant and fromStart and "once" or fromStart and "start" or dormant and "woken" or "near"
    v.hadBoth = v.appears == "once"
    v.special = flags.has(obj.smarts, flags.special)
    v.zone = flags.get(obj.smarts, flags.zone, 4)
    v.depth = flags.get(obj.smarts, flags.depth, 8)
end

local function saveCommon(obj, v)
    local value = obj.smarts
    value = flags.set(value, flags.dormant, v.appears == "woken" or v.appears == "once")
    value = flags.set(value, flags.fromStart, v.appears == "start" or v.appears == "once")
    value = flags.set(value, flags.special, v.special)
    value = flags.put(value, flags.zone, 4, v.zone)
    value = flags.put(value, flags.depth, 8, v.depth)
    obj.smarts = value
end

local zones = {}
for i = 0, 3 do zones[i + 1] = { value = i, label = text("Zone" .. i) } end

-- From the back to the front, as the game draws them; the player is at the depth 6.
local depths = {}
for i, value in ipairs({ 7, 0, 1, 6, 2, 3, 4, 5 }) do depths[i] = { value = value, label = text("Depth" .. value) } end

local function common(obj, v, fields)
    local function add(field) fields[#fields + 1] = field end
    local waker = kinds.categoryOf(obj.logic) == "waker"
    add({ kind = "separator" })
    local appears = {
        { value = "near", label = text("AppearsNear") }, { value = "start", label = text("AppearsStart") },
        { value = "woken", label = text("AppearsWoken") }
    }
    if v.hadBoth then appears[4] = { value = "once", label = text("AppearsOnce") } end
    add({ kind = "choice", id = "appears", label = text("Appears"), options = appears, hint = text("AppearsHint") })
    add({ kind = "choice", id = "zone", label = text("Zone"), options = zones, hint = text("ZoneHint") })
    add({ kind = "choice", id = "depth", label = text("Depth"), options = depths, hint = text("DepthHint") })
    add({
        kind = "links", link = "link", label = text(waker and "Wakes" or "WakesNext"),
        hint = text(waker and "WakesHint" or "WakesNextHint")
    })
    add({ kind = "links", link = "link", incoming = true, label = text("LinkedBy"), rows = 2 })
    return fields
end

local function editor(title, open, layout, save)
    return {
        title = title,
        open = function(obj, v)
            openCommon(obj, v)
            open(obj, v)
        end,
        layout = function(obj, v, ctx) return common(obj, v, layout(obj, v, ctx)) end,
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
waker.changed = function(obj, v, ctx, field)
    if field == "reach" then obj.user1 = v.reach end
end

-- What the numbers of a kind mean is in kinds.lua; those of others are only numbered.
local function countParameters(obj, v)
    local named = kinds.get(obj.logic).parameters or {}
    v.count = math.max(math.min(assets.counts[obj.logic] or 0, maxParameters), #named)
    for i = 1, maxParameters do
        v["parameter" .. i] = obj["user" .. i]
        if v["parameter" .. i] ~= 0 then v.count = math.max(v.count, i) end
    end
end

local function openFlags(obj, v)
    local kind = kinds.get(obj.logic)
    for _, flag in ipairs(kind.flags or {}) do v["flag" .. flag[1]] = flags.has(obj.smarts, flag[1]) end
    v.chosen = {}
    for i, choice in ipairs(kind.choices or {}) do
        local bits = flags.get(obj.smarts, 1, choice[2] + 1)
        for _, option in ipairs(choice[3]) do
            local same = option[1] == bits
            for _, other in ipairs(option[3] or {}) do same = same or other == bits end
            if same then v["choice" .. i] = option[1] end
        end
        v.chosen[i] = v["choice" .. i] -- what the map has can be another number that works the same, and stays then
    end
end

-- Kinds of the same category that the map can have, or all of them when the object has none yet or nothing is known
-- about it.
local function kindField(obj, ctx)
    local category = kinds.categoryOf(obj.logic)
    local options = {}
    for _, kind in ipairs(ctx.logics()) do
        if obj.logic == "" or kinds.categoryOf(kind) == category then
            local picture = assets.picture(kind, ctx)
            options[#options + 1] = { value = kind, imageSet = picture.imageSet, index = picture.frame - 1, hint = kind }
        end
    end
    if #options == 0 then return { kind = "text", id = "kind", label = text("Kind") } end -- the files aren't there
    return { kind = "imageChoice", id = "kind", options = options }
end

local object = editor(function(obj, v)
    local category = kinds.categoryOf(obj.logic)
    return text((v.kind == "" or category == "other") and "Object" or "Category_" .. category)
end, function(obj, v)
    v.kind = obj.logic
    countParameters(obj, v)
    openFlags(obj, v)
end, function(obj, v, ctx)
    local fields = { kindField(obj, ctx) }
    fields[1].invalid = v.kind == ""
    if v.kind == "" then return fields end
    local kind = kinds.get(obj.logic)
    for i, choice in ipairs(kind.choices or {}) do
        local options = {}
        for at, option in ipairs(choice[3]) do options[at] = { value = option[1], label = text(option[2]) } end
        fields[#fields + 1] = { kind = "choice", id = "choice" .. i, label = text(choice[1]), options = options }
    end
    local names = kind.parameters or {}
    for i = 1, v.count do
        fields[#fields + 1] = {
            kind = "number", id = "parameter" .. i, sameRow = i % 2 == 0,
            label = names[i] and text(names[i]) or "{EditObj_Lomax.Parameter} " .. i,
            hint = names[i] == "Chain" and text("ChainHint") or nil
        }
    end
    for _, flag in ipairs(kind.flags or {}) do
        fields[#fields + 1] = {
            kind = "checkbox", id = "flag" .. flag[1], label = text(flag[2]), hint = flag[3] and text(flag[3])
        }
    end
    if kind[1] == "other" then
        fields[#fields + 1] = { kind = "checkbox", id = "special", label = text("Special"), hint = text("SpecialHint") }
    end
    return fields
end, function(obj, v)
    for i = 1, v.count do obj["user" .. i] = v["parameter" .. i] end
    local kind = kinds.get(obj.logic)
    for _, flag in ipairs(kind.flags or {}) do
        obj.smarts = flags.set(obj.smarts, flag[1], v["flag" .. flag[1]])
    end
    for i, choice in ipairs(kind.choices or {}) do
        local value = v["choice" .. i]
        if value ~= v.chosen[i] then
            obj.smarts = flags.put(obj.smarts, 1, choice[2] + 1, value)
            v.chosen[i] = value
        end
    end
end)

-- The path of a platform follows right away.
local function showChange(obj, v, field)
    local parameter, flag = field:match("^parameter(%d+)$"), field:match("^flag(%d+)$")
    if parameter then obj["user" .. parameter] = v[field] end
    if flag then obj.smarts = flags.set(obj.smarts, tonumber(flag), v[field]) end
    local choice = field:match("^choice(%d+)$")
    if choice then
        obj.smarts = flags.put(obj.smarts, 1, kinds.get(obj.logic).choices[tonumber(choice)][2] + 1, v[field])
    end
end

object.changed = function(obj, v, ctx, field)
    showChange(obj, v, field)
    if field == "kind" and v.kind ~= obj.logic then
        kinds.create(obj, v.kind)
        openCommon(obj, v)
        countParameters(obj, v)
        openFlags(obj, v)
    end
end

return { pot = pot, waker = waker, object = object }

end
