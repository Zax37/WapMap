-- "Easy edit" window, one for all objects: it depends on the value of the object. How it works: ../claw/editors.lua.
return function(assets, objects)

local text = function(key) return "EditObj_Gex." .. key end
local smallest, biggest = -2147483647, 2147483647

local function hasFlag(value, flag) return math.floor(value / flag) % 2 == 1 end
local function round(value) return math.floor(value + 0.5) end

-- The layers of the game go up to 8, and what is seen of them is only what they are in front of.
local layers = {}
for i, name in ipairs({ "LayerBehind", "LayerNear1", "LayerNear2", "LayerNear3", "LayerFront1", "LayerFront2", "LayerFront3", "LayerTop" }) do
    layers[i] = { value = i - 1, label = text(name) }
end

-- Registers in the window: those that mean something here have a view, and the ones that this object or its type also has
-- are among the details. "shown" remembers what the fields were filled with, so that only what the user changes is
-- written: the map is more precise than pixels and seconds.
local function findRegisters(obj, v)
    v.known = objects.describe(v.value, assets.values)
    v.others = v.others or {}
    v.shown = {}
    local viewed, usual = {}, {}
    for _, entry in ipairs(v.known.registers or {}) do viewed[entry[1]] = objects.views[entry[2]] end
    for _, pair in ipairs(assets.usual[obj.logic] and assets.usual[obj.logic].registers or {}) do usual[pair[1]] = true end
    for _, number in ipairs(objects.registers) do
        local value, view = objects.register(obj, number), viewed[number]
        if usual[number] or value ~= 0 then v.others[number] = true end
        if view and view.kind == "flags" then
            for _, flag in ipairs(view) do
                local id = "register" .. number .. "flag" .. flag[1]
                v[id] = hasFlag(value, flag[1])
                v.shown[id] = v[id]
            end
        end
        local id = "register" .. number
        v[id] = view and view.factor and round(value * view.factor) or value
        v.shown[id] = v[id]
    end
    v.viewed = viewed
end

local function read(obj, v)
    v.value, v.fromStart = objects.valueOf(obj), objects.isFromStart(obj)
    v.power = v.value
    v.layer, v.text = obj.z, obj.name
    findRegisters(obj, v)
end

local function write(obj, v)
    local smarts = objects.join(v.value, v.fromStart)
    if obj.smarts ~= smarts then obj.smarts = smarts end
    if obj.z ~= v.layer then obj.z = v.layer end
    if obj.name ~= v.text then obj.name = v.text end
    for _, number in ipairs(objects.registers) do
        local field, id, view = objects.fieldOf[number], "register" .. number, v.viewed[number]
        if v[id] ~= v.shown[id] then
            local value = view and view.factor and round(v[id] / view.factor) or v[id]
            obj[field] = math.max(math.min(value, biggest), smallest)
            v.shown[id] = v[id]
        end
        if view and view.kind == "flags" then
            for _, flag in ipairs(view) do
                local flagId = id .. "flag" .. flag[1]
                if v[flagId] ~= v.shown[flagId] then
                    obj[field] = obj[field] + (v[flagId] and flag[1] or -flag[1])
                    v.shown[flagId] = v[flagId]
                end
            end
        end
    end
end

local function withCurrent(options, current)
    local result = {}
    for i, option in ipairs(options) do
        if option.value == current then return options end
        result[i] = option
    end
    result[#result + 1] = { value = current, label = tostring(current) }
    return result
end

-- The fields of a register that has a view. Numbers go two in a row; "left" tells that there's a place next to the last one.
local function addRegister(v, number, name, add, left)
    local view, id = objects.views[name], "register" .. number
    local hint = view.hint and text(view.hint)
    if view.kind == "flags" then
        for _, flag in ipairs(view) do
            add({ kind = "checkbox", id = id .. "flag" .. flag[1], label = text(flag[2]), hint = text(flag[2] .. "Hint") })
        end
        return false
    elseif view.kind == "choice" or view.kind == "level" and #assets.levels > 0 then
        local options = view.options
        if view.kind == "level" then
            options = {}
            if view.same then options[1] = { value = -1, label = text("ThisLevel") } end
            if view.none then options[1] = { value = -1, label = text("NoLevel") } end
            for _, level in ipairs(assets.levels) do options[#options + 1] = level end
        end
        add({ kind = "choice", id = id, label = text(name), options = withCurrent(options, v[id]), hint = hint })
        return false
    end
    add({ kind = "number", id = id, min = smallest, max = biggest, label = text(name), hint = hint, sameRow = left })
    return not left
end

-- All types that the level has pictures for.
local function kindField(obj, v, ctx)
    local options = {}
    for _, kind in ipairs(ctx.logics()) do
        local positions = assets.positions[kind]
        if positions then
            options[#options + 1] = {
                value = kind, imageSet = assets.imageSet(kind), index = positions[assets.first[kind]],
                hint = objects.name(obj, assets.usual[kind], assets.values, true)
            }
        end
    end
    if #options == 0 then return { kind = "text", id = "kind", label = text("Type"), invalid = v.kind == "" } end
    return { kind = "imageChoice", id = "kind", options = options, invalid = v.kind == "" }
end

local function powerFields(v, fields)
    local options = {}
    for i, power in ipairs(objects.powers) do
        options[i] = { value = power.value, imageSet = assets.powers, index = power.frame, hint = text(power.name) }
    end
    fields[#fields + 1] = { kind = "imageChoice", id = "power", options = options, columns = 5 }
end

return { object = {
    title = function(obj, v)
        if v.new and v.kind == "" then return text("Object") end
        return text(v.known.power and "Power" or v.known.name)
    end,
    open = function(obj, v)
        v.new, v.kind, v.details = obj.logic == "", obj.logic, false
        v.button = obj.smarts -- of the toolbar, for a new object without a type
        read(obj, v)
    end,
    layout = function(obj, v, ctx)
        local fields = {}
        local function add(field) fields[#fields + 1] = field end
        if v.new then
            add(kindField(obj, v, ctx))
            if v.kind == "" then return fields end
        end
        local known = v.known
        if known.power then
            powerFields(v, fields)
        else
            local sort = known.sort or known.name
            if objects.explained[sort] then add({ kind = "label", label = text(sort .. "Hint") }) end
        end
        if known.text or v.text ~= "" then add({ kind = "text", id = "text", label = text("Text"), rows = 4 }) end
        local left = false
        for _, entry in ipairs(known.registers or {}) do left = addRegister(v, entry[1], entry[2], add, left) end
        if #fields > 0 then add({ kind = "separator" }) end
        add({ kind = "choice", id = "layer", label = text("Layer"), options = withCurrent(layers, obj.z), hint = text("LayerHint") })
        add({ kind = "checkbox", id = "fromStart", label = text("FromStart"), hint = text("FromStartHint") })
        add({ kind = "links", link = "with", hint = text("WithHint"), rows = 3 })
        add({ kind = "links", link = "with", incoming = true, label = text("WithBy"), rows = 2 })
        -- What only has a number in the game.
        add({ kind = "checkbox", id = "details", label = text("Details"), hint = text("DetailsHint") })
        if v.details then
            if not known.power then
                add({ kind = "number", id = "value", label = text("Value"), min = 0, max = 16383, hint = text("ValueHint") })
            end
            left = false
            for _, number in ipairs(objects.registers) do
                if v.others[number] and not v.viewed[number] and not (known.power and number == 12) then
                    add({
                        kind = "number", id = "register" .. number, min = smallest, max = biggest, sameRow = left,
                        label = "{EditObj_Gex.Register} " .. number, hint = text("RegisterHint")
                    })
                    left = not left
                end
            end
        end
        return fields
    end,
    changed = function(obj, v, ctx, field)
        if field == "kind" then
            obj.logic = v.kind
            objects.prepare(obj, assets.usual[v.kind])
            if v.button ~= 0 then obj.smarts = v.button end
            v.others = {}
            return read(obj, v)
        elseif field == "power" then
            for _, power in ipairs(objects.powers) do
                if power.value == v.power then objects.setPower(obj, power) end
            end
            return read(obj, v)
        end
        write(obj, v)
        if field == "value" then findRegisters(obj, v) end
    end,
    save = write,
    next = function(obj, v) v.new = false end,
} }

end
