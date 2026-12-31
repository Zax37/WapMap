return include("chains") {
    tiles = include("hauntedtiles"), near = 5, reach = 40, instead = { g = "a" },
    brushes = {
        { name = "Ground", name_PL = "Ziemia", icon = 79, ground = "g" },
        { name = "Floating ground", name_PL = "Ziemia w powietrzu", icon = 234, ground = "a" },
        { name = "Tree", name_PL = "Drzewo", icon = 26, thing = "tree" },
        { name = "Small tree", name_PL = "Małe drzewo", icon = 573, thing = "small tree" },
        { name = "Old tree", name_PL = "Stare drzewo", icon = 108, thing = "old tree" },
        { name = "Cross", name_PL = "Krzyż", icon = 215, thing = "cross" },
        { name = "Small cross", name_PL = "Mały krzyż", icon = 40, thing = "small cross" },
        { name = "Post", name_PL = "Słupek", icon = 299, thing = "post" },
        { name = "Stone", name_PL = "Kamień", icon = 172, thing = "stone" },
    },
}
