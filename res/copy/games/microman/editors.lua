-- "Easy edit" windows. How they work: ../claw/editors.lua. What each kind has is in kinds.lua.
return function(assets, kinds)

local text = function(key) return "EditObj_MicroMan." .. key end
local smallest, biggest = -32768, 32767 -- the game has numbers of 16 bits


local function number(id, label, hint, sameRow)
    return {
        kind = "number", id = id, label = text(label), min = smallest, max = biggest, hint = hint and text(hint), sameRow = sameRow
    }
end

local function choice(id, label, options, current)
    for _, option in ipairs(options) do
        if option.value == current then return { kind = "choice", id = id, label = text(label), options = options } end
    end
    local result = { { value = current, label = tostring(current) } }
    for _, option in ipairs(options) do result[#result + 1] = option end
    return { kind = "choice", id = id, label = text(label), options = result }
end

local allWays = {
    { value = 4, label = text("Left") }, { value = 6, label = text("Right") },
    { value = 8, label = text("Up") }, { value = 2, label = text("Down") },
}
local sides = { allWays[1], allWays[2] }
local returns = {
    { value = 0, label = text("Always") }, { value = kinds.onlyOnce, label = text("OnlyOnce") },
    { value = kinds.staysAsLeft, label = text("StaysAsLeft") },
}

local function hasFlag(value, flag) return math.floor(value / flag) % 2 == 1 end
local function setFlag(value, flag, on)
    if hasFlag(value, flag) == on then return value end
    return on and value + flag or value - flag
end

-- Fields that are shown as they are: the group in kinds.lua, id, field of the object.
local plain = {
    { "elevator", "distance", "user1" }, { "direction", "direction", "direction" }, { "facing", "facing", "faceDir" },
    { "fights", "health", "health" }, { "fights", "damage", "damage" }, { "delay", "delay", "timeDelay" },
    { "pause", "pause", "user1" }, { "tiles", "tileIn", "user2" }, { "tiles", "tileOut", "user3" },
    { "muzzle", "muzzleX", "moveResX" }, { "muzzle", "muzzleY", "moveResY" }, { "weapon", "weapon", "user1" },
    { "hidden", "pause", "user1" }, { "hidden", "viewBottom", "user2" }, { "hidden", "wait", "user3" },
    { "hidden", "shots", "user4" }, { "heights", "firstY", "user1" }, { "heights", "secondY", "user2" },
    { "stop", "stopAt", "user1" }, { "stop", "waitBefore", "user2" }, { "stop", "waitAfter", "user3" },
    { "edge", "edge", "user1" }, { "return", "returnX", "user1" }, { "return", "returnY", "user2" },
    { "range", "minX", "minX" }, { "range", "maxX", "maxX" }, { "again", "mapFlags", "dynamicFlags" },
    { "fights", "mapFlags", "dynamicFlags" },
}

local function read(obj, v)
    local kind = kinds[obj.logic]
    if not kind then return end
    for _, entry in ipairs(plain) do
        if kind.fields[entry[1]] then v[entry[2]] = obj[entry[3]] end
    end
    v.logic, v.set = obj.logic, obj.imageSet
    if kind.fields.target then
        v.finishes = obj.user1 == kinds.theEnd
        v.target = { x = obj.user1, y = obj.user2 }
    end
    if kind.fields.edge then v.hanging = hasFlag(obj.drawFlags, 4) end
end

local function write(obj, v)
    local kind = kinds[obj.logic]
    if not kind then return end
    local facing, direction = obj.faceDir, obj.direction
    for _, entry in ipairs(plain) do
        if kind.fields[entry[1]] and obj[entry[3]] ~= v[entry[2]] then obj[entry[3]] = v[entry[2]] end
    end
    -- Pictures look to the left.
    if kind.fields.facing and obj.faceDir ~= facing then
        obj.drawFlags = setFlag(obj.drawFlags, kinds.mirror, obj.faceDir == 6)
    elseif obj.logic == "Dog" and obj.direction ~= direction then
        obj.drawFlags = setFlag(obj.drawFlags, kinds.mirror, obj.direction == 6)
        obj.faceDir = obj.direction
    end
    if kind.fields.target then
        if v.finishes then
            if obj.user1 ~= kinds.theEnd then obj.user1, obj.user2 = kinds.theEnd, kinds.theEnd end
        elseif obj.user1 ~= v.target.x or obj.user2 ~= v.target.y then
            obj.user1, obj.user2 = v.target.x, v.target.y
        end
    end
    if kind.fields.edge then obj.drawFlags = setFlag(obj.drawFlags, 4, v.hanging) end
end

local function layoutOf(obj, v)
    local has = kinds[obj.logic].fields
    local fields = {}
    local function add(field) fields[#fields + 1] = field end
    if has.elevator then
        local options = {}
        for i, name in ipairs(kinds.elevators) do options[i] = { value = name, label = text(name .. "Moves") } end
        add({ kind = "choice", id = "logic", label = text("Moves"), options = options })
    end
    if has.tiles then
        local options = {}
        for i, block in ipairs(kinds.blocks) do
            options[i] = { value = "GAME_SET" .. block.set, imageSet = "GAME_SET" .. block.set, index = 0 }
        end
        add({ kind = "imageChoice", id = "set", options = options, columns = 3 })
    end
    if has.weapon then
        local options = {}
        for i, weapon in ipairs(kinds.weapons) do
            options[i] = { value = weapon.value, imageSet = "GAME_SET" .. weapon.set, index = 0, hint = text(weapon.name) }
        end
        add({ kind = "imageChoice", id = "weapon", options = options, columns = 5 })
    end
    if has.size then
        local options = {}
        for i, energy in ipairs(kinds.energies) do
            options[i] = {
                value = "GAME_SET" .. energy.set, imageSet = "GAME_SET" .. energy.set, index = 0, hint = text(energy.name)
            }
        end
        add({ kind = "imageChoice", id = "set", options = options, columns = 2 })
    end
    if has.mirror then add({ kind = "label", label = text(obj.logic .. "Hint") }) end
    if has.direction then add(choice("direction", "Direction", allWays, obj.direction)) end
    if has.facing then add(choice("facing", "Facing", obj.logic == "BubbleShip" and allWays or sides, obj.faceDir)) end
    if has.elevator then add(number("distance", "Distance", "DistanceHint")) end
    if has.range then
        add(number("minX", "MinX", "RangeHint"))
        add(number("maxX", "MaxX", "RangeHint", true))
    end
    if has.heights then
        add(number("firstY", "FirstY", "HeightsHint"))
        add(number("secondY", "SecondY", "HeightsHint", true))
    end
    if has.target then
        add({ kind = "checkbox", id = "finishes", label = text("Finishes") })
        if not v.finishes then add({ kind = "point", id = "target", label = text("Target") }) end
    end
    if has.stop then
        add(number("stopAt", "StopAt", "StopAtHint"))
        add(number("waitBefore", "WaitBefore", "WaitHint"))
        add(number("waitAfter", "WaitAfter", "WaitHint", true))
    end
    if has["return"] then
        add({ kind = "label", label = text("Return") })
        add(number("returnX", "Across", "ReturnHint"))
        add(number("returnY", "Down", "ReturnHint", true))
    end
    if has.fights and not has.mirror then
        add(number("health", "Health", "HealthHint"))
        add(number("damage", "Damage", "DamageHint", true))
    end
    if has.muzzle then
        add(number("muzzleX", "MuzzleX", "MuzzleHint"))
        add(number("muzzleY", "MuzzleY", "MuzzleHint", true))
    end
    if has.pause or has.hidden then add(number("pause", "Pause", "PauseHint")) end
    if has.delay then add(number("delay", "Delay", "DelayHint")) end
    if has.tiles then
        for _, tile in ipairs({ number("tileOut", "TileOut", "TileOutHint"), number("tileIn", "TileIn", "TileInHint") }) do
            tile.pickTile = true
            add(tile)
        end
    end
    if has.hidden then
        add(number("shots", "Shots", "ShotsHint", true))
        add(number("wait", "Rise", "RiseHint"))
        add(number("viewBottom", "ViewBottom", "ViewBottomHint", true))
    end
    if has.edge then
        add({ kind = "checkbox", id = "hanging", label = text("Hanging") })
        add(number("edge", "Edge", "EdgeHint"))
    end
    if has.fights or has.again then
        local field = choice("mapFlags", "Returns", returns, obj.dynamicFlags)
        field.hint = text("ReturnsHint")
        add(field)
    end
    if #fields == 0 then add({ kind = "label", label = text("NothingToSet") }) end
    return fields
end

-- A picture chosen here changes also the size.
local function setPicture(obj, list, set)
    for _, entry in ipairs(list) do
        if "GAME_SET" .. entry.set == set and obj.imageSet ~= set then
            obj.imageSet = set
            if entry.width then obj.width = entry.width end
            if entry.height then obj.height = entry.height end
            if entry.hitRect then obj.hitRect = entry.hitRect end
        end
    end
end

local function changed(obj, v, ctx, field)
    if field == "kind" then
        kinds.create(obj, v.kind)
        return read(obj, v)
    end
    if field == "logic" then obj.logic = v.logic end
    if field == "set" then setPicture(obj, kinds[obj.logic].fields.size and kinds.energies or kinds.blocks, v.set) end
    if field == "weapon" then
        for _, weapon in ipairs(kinds.weapons) do
            if weapon.value == v.weapon then obj.imageSet = "GAME_SET" .. weapon.set end
        end
    end
    write(obj, v)
end

local function kindField(v)
    local options = {}
    for i, name in ipairs(kinds.enemies) do
        options[i] = { value = name, imageSet = kinds[name].set or assets.markers, index = 0, hint = text(name) }
    end
    return { kind = "imageChoice", id = "kind", options = options, invalid = v.kind == "" }
end

local function editor(title)
    return {
        title = text(title),
        open = function(obj, v)
            v.new, v.kind = obj.logic == "", obj.logic
            read(obj, v)
        end,
        layout = function(obj, v)
            local fields = v.new and { kindField(v) } or {}
            if not kinds[obj.logic] then return fields end
            if title == "Enemy" and not v.new then fields[#fields + 1] = { kind = "label", label = text(obj.logic) } end
            for _, field in ipairs(layoutOf(obj, v)) do fields[#fields + 1] = field end
            return fields
        end,
        changed = changed,
        save = write,
        next = function(obj, v)
            v.new = false
        end,
    }
end

return {
    elevator = editor("Elevator"), enemy = editor("Enemy"), FadeBlock = editor("FadeBlock"), Spring = editor("Spring"),
    Transporter = editor("Transporter"), Powerup = editor("Powerup"), Energy = editor("Energy"), SaveDisk = editor("SaveDisk"),
}

end
