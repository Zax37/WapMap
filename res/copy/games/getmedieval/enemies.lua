-- Enemies by the name of their logic. Their images are in ENEMIES_<NAME>. The demo only has the first five; the names of the
-- others come from its executable.
local enemies = {
    { logic = "Orc", name = "Orc" },
    { logic = "Bat", name = "Bat" },
    { logic = "Spider", name = "Spider" },
    { logic = "Lycanthrope", name = "Lycanthrope" },
    { logic = "Rat", name = "Rat", noSpawner = true },
    { logic = "RobberThief", name = "Thief", noSpawner = true },
    { logic = "Bat2", name = "Bat 2" },
    { logic = "Spider2", name = "Spider 2" },
    { logic = "Goblin", name = "Goblin" },
    { logic = "Hag", name = "Hag" },
    { logic = "Mauler", name = "Mauler" },
    { logic = "Mummy", name = "Mummy" },
    { logic = "Ogre", name = "Ogre" },
    { logic = "PhantomKnight", name = "Phantom Knight" },
    { logic = "SerpentWoman", name = "Serpent Woman" },
    { logic = "SkeletonWarrior", name = "Skeleton Warrior" },
    { logic = "Troll", name = "Troll" },
    { logic = "Wraith", name = "Wraith" },
    { logic = "Dragon", name = "Dragon" },
}

for _, enemy in ipairs(enemies) do
    enemy.imageSet = "ENEMIES_" .. enemy.logic:upper() .. "_SOUTH_WALK"
    if not enemy.noSpawner then enemy.spawner = "ENEMIES_" .. enemy.logic:upper() .. "SPAWNER" end
end
return enemies
