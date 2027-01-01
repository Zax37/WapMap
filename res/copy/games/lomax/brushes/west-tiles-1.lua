return include("chains") {
    layer = "WEST-TILES-1", tiles = include("westtiles"), scenery = include("scenery"), near = 5, reach = 40, period = 8, instead = { d = "s" },
    split = { s = 15, d = 15 },
    brushes = {
        { name = "Rocks", name_PL = "Skały", icon = 71, ground = "s" },
        { name = "Deep rocks", name_PL = "Głębokie skały", icon = 98, ground = "d" },
        { name = "Tree", name_PL = "Drzewo", icon = 26, thing = { "tree", "tree 2" } },
        { name = "Small tree", name_PL = "Małe drzewo", icon = 165, thing = { "small tree", "small tree 2" } },
        {
            name = "Tree at the lower edge", name_PL = "Drzewo przy dolnej krawędzi", icon = 26,
            thing = { "crown", "crown 2", "crown 3", "crown 4" },
        },
        {
            name = "Small tree at the lower edge", name_PL = "Małe drzewo przy dolnej krawędzi", icon = 165,
            thing = { "small crown", "small crown 2", "small crown 3", "small crown 4" },
        },
        { name = "Dry tree", name_PL = "Uschnięte drzewo", icon = 61, thing = "dry tree" },
        { name = "Cactus", name_PL = "Kaktus", icon = 258, thing = "cactus" },
        { name = "Small cactus", name_PL = "Mały kaktus", icon = 64, thing = { "small cactus", "cactus between rocks" } },
        { name = "Skull", name_PL = "Czaszka", icon = 149, thing = "skull" },
        { name = "Shelter", name_PL = "Szałas", icon = 702, thing = "shelter" },
        { name = "Tent", name_PL = "Tipi", icon = 697, thing = "tent" },
        { name = "Totem", name_PL = "Totem", icon = 753, thing = "totem" },
    },
}
