-- Names that the game has in its maps, and the fields of an object that show them. What only some kinds have is written only
-- for them. The rest goes by the names of the editor: score, health, damage, direction, width, height, speed and hitRect.
local result = {}

local function add(name, field, types)
    result[#result + 1] = { name = name, field = field, types = types, optional = true }
end

add("kind", "tweakX")
add("delay", "timeDelay")
add("flags", "userFlags")
add("draw", "typeFlags")
add("mapFlags", "dynamicFlags")
add("pool", "counter")
add("worth", "points")
add("vx", "speedX")
add("vy", "speedY")
add("facing", "faceDir")
add("muzzleX", "moveResX")
add("muzzleY", "moveResY")

local walking = { "Dog", "Walker", "FlipShooter", "Tank", "RobotBoss", "ShipBoss" }
add("minX", "minX", walking)
add("maxX", "maxX", walking)
add("distance", "user1", { "Elevator", "ShyElevator", "WaitingElevator" })
add("pause", "user1", { "FadeBlock", "HiddenShooter", "WallShooter", "SpinRocket", "Tank" })
add("tileIn", "user2", { "FadeBlock" })
add("tileOut", "user3", { "FadeBlock" })
add("viewBottom", "user2", { "HiddenShooter" })
add("wait", "user3", { "HiddenShooter" })
add("shots", "user4", { "HiddenShooter" })
add("firstY", "user1", { "RobotBoss" })
add("secondY", "user2", { "RobotBoss" })
add("weapon", "user1", { "Powerup" })
add("targetX", "user1", { "Transporter" })
add("targetY", "user2", { "Transporter" })
add("stopAt", "user1", { "BubbleShip" })
add("waitBefore", "user2", { "BubbleShip" })
add("waitAfter", "user3", { "BubbleShip" })
add("viewEdge", "user1", { "ExtendingShooter" })
add("returnX", "user1", { "SaveDisk" })
add("returnY", "user2", { "SaveDisk" })

return result
