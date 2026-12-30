-- All kinds of objects: how a new one starts out and what its window has. The numbers are typical ones.
local kinds = { names = {}, enemies = {} }

-- Bits of "flags", "draw" and "mapFlags".
local immune, takeable, rideable = 16, 8 + 16, 16 + 64
local wholeOnly = 1
local onlyOnce, staysAsLeft = 1, 2
local mirror = 2 -- of drawFlags

kinds.theEnd = -999 -- as the target of a transporter; 999 in the file, which is a real place when all rooms are shown
function kinds.isEnd(obj) return obj.logic == "Transporter" and obj.user1 == kinds.theEnd end
kinds.onlyOnce, kinds.staysAsLeft, kinds.mirror = onlyOnce, staysAsLeft, mirror

-- Objects live in pools with a limited number of places; the second one is drawn before the others.
local pool = 3

local function add(name, set, width, height, fields, start)
    local kind = { name = name, set = set and "GAME_SET" .. set, fields = {}, start = start }
    for _, field in ipairs(fields) do kind.fields[field] = true end
    start.width, start.height = width, height
    start.counter = start.counter or pool
    kinds[name] = kind
    kinds.names[#kinds.names + 1] = name
    return kind
end

local function enemy(name, set, width, height, fields, start)
    fields[#fields + 1] = "fights"
    start.damage = start.damage or 1
    start.dynamicFlags = start.dynamicFlags or staysAsLeft
    local kind = add(name, set, width, height, fields, start)
    kinds.enemies[#kinds.enemies + 1] = name
    return kind
end

local function rect(x1, y1, x2, y2) return { x1 = x1, y1 = y1, x2 = x2, y2 = y2 } end

kinds.elevators = { "Elevator", "WaitingElevator", "ShyElevator" }
for _, name in ipairs(kinds.elevators) do
    add(name, 22, 42, 5, { "elevator", "direction", "delay" },
        { userFlags = rideable, typeFlags = wholeOnly, direction = 8, user1 = 100 })
end
add("FadeBlock", 27, 32, 20, { "pause", "delay", "tiles" },
    { userFlags = immune, typeFlags = wholeOnly, user2 = 1, user3 = 29 })
add("Spring", 58, 19, 34, {}, { userFlags = rideable, typeFlags = wholeOnly }).frame = 3
add("Transporter", 42, 29, 14, { "target" }, { userFlags = immune, typeFlags = wholeOnly })
add("Powerup", 36, 14, 16, { "weapon", "again" },
    { userFlags = takeable, typeFlags = wholeOnly, dynamicFlags = staysAsLeft, hitRect = rect(0, 0, 13, 15), user1 = 1 })
add("Energy", 56, 17, 13, { "size", "again" },
    { userFlags = takeable, typeFlags = wholeOnly, dynamicFlags = staysAsLeft, hitRect = rect(1, 1, 15, 11) })
add("SaveDisk", 59, 26, 26, { "return" }, { typeFlags = wholeOnly, counter = 2, user1 = 48 })

enemy("Dog", 23, 50, 32, { "range", "direction" },
    { health = 12, direction = 4, faceDir = 4, hitRect = rect(1, 1, 48, 30) })
enemy("Walker", 50, 27, 38, { "range", "facing" },
    { health = 6, damage = 2, direction = 4, faceDir = 4, hitRect = rect(3, 2, 23, 32) })
enemy("FlipShooter", 49, 49, 19, { "range", "facing" },
    { health = 12, damage = 2, direction = 4, faceDir = 4, hitRect = rect(1, 1, 25, 16) })
enemy("Tank", 25, 39, 63, { "range", "facing", "pause", "muzzle" },
    { health = 16, direction = 4, faceDir = 4, moveResX = 14, moveResY = 2, hitRect = rect(10, 0, 30, 30) })
enemy("WallShooter", 31, 9, 17, { "facing", "pause", "muzzle" },
    { health = 3, faceDir = 4, moveResX = 3, hitRect = rect(0, 0, 9, 17) })
enemy("HiddenShooter", 30, 28, 21, { "hidden" },
    { health = 2, drawFlags = 1, moveResX = 16, moveResY = 4, user3 = 18, user4 = 2, dynamicFlags = 0,
      hitRect = rect(5, 2, 23, 14) })
enemy("ExtendingShooter", 54, 21, 32, { "edge" },
    { health = 2, damage = 2, drawFlags = 1 + 4, user1 = 20, dynamicFlags = 0, hitRect = rect(2, 1, 19, 31) })
enemy("CircleShooter", 51, 32, 20, {}, { userFlags = immune, typeFlags = wholeOnly, damage = 0, dynamicFlags = 0, counter = 2 })
enemy("SpinShooter", 57, 19, 19, {}, { health = 3, hitRect = rect(1, 1, 18, 18) })
enemy("SpinRocket", 32, 19, 13, { "pause" }, { health = 1, dynamicFlags = 0, hitRect = rect(1, 2, 18, 11) })
enemy("Magnet", 52, 39, 25, { "facing" }, { health = 50, direction = 4, faceDir = 4, hitRect = rect(1, 1, 38, 23) })
enemy("BubbleShip", 53, 62, 28, { "direction", "facing", "stop" },
    { health = 9999, damage = 2, direction = 6, faceDir = 6, drawFlags = mirror, dynamicFlags = onlyOnce, user1 = 256,
      hitRect = rect(5, 5, 55, 23) })
enemy("RobotBoss", 24, 115, 54, { "range", "heights", "facing", "muzzle" },
    { health = 40, damage = 4, points = 1000, direction = 4, faceDir = 4, moveResX = 57, moveResY = 6, typeFlags = wholeOnly,
      user1 = 92, user2 = 212, hitRect = rect(30, 0, 85, 40) })
enemy("ShipBoss", 53, 62, 28, { "range", "facing" },
    { health = 100, damage = 7, direction = 4, faceDir = 4, hitRect = rect(10, 3, 50, 25) })
-- They look like the player, so there's no picture.
for _, name in ipairs({ "MirrorAcross", "MirrorOver", "MirrorBoth" }) do
    enemy(name, nil, 0, 0, { "mirror" }, { userFlags = immune, damage = 0, dynamicFlags = 0 })
end

-- The set of pictures belongs to what the thing is, and the game doesn't choose it by itself.
kinds.weapons = {
    { value = 1, name = "Double", set = 36 }, { value = 2, name = "HighJump", set = 37 },
    { value = 3, name = "Triple", set = 38 }, { value = 4, name = "Homing", set = 39 },
    { value = 5, name = "Invincible", set = 40 },
}
kinds.energies = {
    { set = 56, name = "BigEnergy", width = 17, height = 13, hitRect = rect(1, 1, 15, 11) },
    { set = 55, name = "SmallEnergy", width = 11, height = 9, hitRect = rect(1, 1, 9, 7) },
}
kinds.blocks = { { set = 27, width = 32 }, { set = 28, width = 16 }, { set = 29, width = 16 } }

local roomWidth, roomHeight = 16 * 32, 16 * 20 -- rooms are next to each other when all of them are shown

function kinds.create(obj, name)
    local kind = kinds[name]
    obj.logic = name
    if kind.set then obj.imageSet = kind.set end
    for field, value in pairs(kind.start) do obj[field] = value end
    if kind.fields.range then
        local left = math.floor(obj.x / roomWidth) * roomWidth
        obj.minX, obj.maxX = math.max(obj.x - 80, left), math.min(obj.x + 80, left + roomWidth)
    end
    if kind.fields.target then obj.user1, obj.user2 = obj.x, math.max(obj.y - 80, math.floor(obj.y / roomHeight) * roomHeight) end
    if kind.fields.hidden then obj.user2 = obj.y + math.floor(kind.start.height / 2) end
end

return kinds
