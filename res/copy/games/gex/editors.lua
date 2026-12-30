-- "Easy edit" window, one for all objects: it depends on the value of the object. How it works: ../claw/editors.lua.
return function(assets, objects)

local text = function(key) return "EditObj_Gex." .. key end
local smallest, biggest = -2147483647, 2147483647
local maxLinks = 8

-- Registers in the window: those that mean something, and those that this object or its type has.
local function findRegisters(obj, v)
    local known = objects.known[v.value]
    local names = known and known.registers or {}
    v.registers = v.registers or {}
    local usual = {}
    for _, pair in ipairs(assets.usual[obj.logic] and assets.usual[obj.logic].registers or {}) do usual[pair[1]] = true end
    for _, number in ipairs(objects.registers) do
        if names[number] or usual[number] or objects.register(obj, number) ~= 0 then v.registers[number] = true end
        v["register" .. number] = objects.register(obj, number)
    end
end

local function read(obj, v)
    v.value, v.fromStart = objects.valueOf(obj), objects.isFromStart(obj)
    v.power = v.value
    v.layer, v.text = obj.z + 1, obj.name
    v.links = 0
    for i = 1, maxLinks do
        v["link" .. i] = obj["user" .. i]
        if v["link" .. i] ~= 0 then v.links = i end
    end
    findRegisters(obj, v)
end

local function write(obj, v)
    local smarts = objects.join(v.value, v.fromStart)
    if obj.smarts ~= smarts then obj.smarts = smarts end
    if obj.z ~= v.layer - 1 then obj.z = v.layer - 1 end
    if obj.name ~= v.text then obj.name = v.text end
    for i = 1, maxLinks do
        if obj["user" .. i] ~= v["link" .. i] then obj["user" .. i] = v["link" .. i] end
    end
    for _, number in ipairs(objects.registers) do
        local field, value = objects.fieldOf[number], v["register" .. number]
        if obj[field] ~= value then obj[field] = value end
    end
end

-- All types that the level has pictures for.
local function kindField(v, ctx)
    local options = {}
    for _, kind in ipairs(ctx.logics()) do
        local positions = assets.positions[kind]
        if positions then
            options[#options + 1] = {
                value = kind, imageSet = assets.imageSet(kind), index = positions[assets.first[kind]], hint = kind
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
    title = text("Object"),
    open = function(obj, v)
        v.new, v.kind = obj.logic == "", obj.logic
        read(obj, v)
    end,
    layout = function(obj, v, ctx)
        local fields = {}
        local function add(field) fields[#fields + 1] = field end
        if v.new then
            add(kindField(v, ctx))
            if v.kind == "" then return fields end
        end
        local known = objects.known[v.value]
        if known and known.power then
            powerFields(v, fields)
        else
            local name = known and "{EditObj_Gex." .. known.name .. "}" or "{EditObj_Gex.Object}"
            local kind = obj.logic ~= objects.markType and "  ({EditObj_Gex.Type} " .. obj.logic .. ")" or ""
            add({ kind = "label", label = name .. kind })
        end
        if known and known.text or v.text ~= "" then
            add({ kind = "text", id = "text", label = text("Text"), rows = 4 })
        end
        if not (known and known.power) then
            local names = known and known.registers or {}
            local left = false
            for _, number in ipairs(objects.registers) do
                if v.registers[number] then
                    add({
                        kind = "number", id = "register" .. number, min = smallest, max = biggest, sameRow = left,
                        label = names[number] and text(names[number]) or "{EditObj_Gex.Register} " .. number,
                        hint = objects.hints[names[number]] and text(objects.hints[names[number]]),
                    })
                    left = not left
                end
            end
        end
        add({ kind = "separator" })
        if not (known and known.power) then
            add({ kind = "number", id = "value", label = text("Value"), min = 0, max = 16383, hint = text("ValueHint") })
        end
        add({
            kind = "number", id = "layer", label = text("Layer"), min = 1, max = 16, hint = text("LayerHint"),
            sameRow = not (known and known.power)
        })
        add({ kind = "checkbox", id = "fromStart", label = text("FromStart"), hint = text("FromStartHint") })
        for i = 1, math.min(v.links + 1, maxLinks) do
            add({
                kind = "number", id = "link" .. i, label = text("With"), min = 0, max = biggest, hint = text("WithHint"),
                sameRow = i % 2 == 0
            })
        end
        return fields
    end,
    changed = function(obj, v, ctx, field)
        if field == "kind" then
            obj.logic = v.kind
            local value = obj.smarts
            objects.prepare(obj, assets.usual[v.kind])
            if value ~= 0 then obj.smarts = value end -- it was chosen with the button
            v.registers = {}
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
