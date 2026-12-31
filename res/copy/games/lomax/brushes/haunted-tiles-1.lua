return include("chains") {
    layer = "HAUNTED-TILES-1", tiles = include("hauntedtiles"), near = 5, reach = 40, instead = { g = "a" },
    brushes = {
        { name = "Ground", name_PL = "Ziemia", icon = 79, ground = "g" },
        { name = "Floating ground", name_PL = "Ziemia w powietrzu", icon = 234, ground = "a" },
        { name = "Tree", name_PL = "Drzewo", icon = 26, thing = "tree" },
        { name = "Leaning tree by a slope", name_PL = "Pochylone drzewo przy zboczu", icon = 1639, thing = { "leaning tree", "tree leaning left" } },
        { name = "Small tree by a slope", name_PL = "Małe drzewo przy zboczu", icon = 573, thing = "small tree" },
        { name = "Old tree", name_PL = "Stare drzewo", icon = 108, thing = { "old tree", "bent tree" } },
        { name = "Branch on a slope", name_PL = "Gałąź na zboczu", icon = 155, thing = { "branch", "branch uphill" } },
        { name = "Cross", name_PL = "Krzyż", icon = 215, thing = "cross" },
        { name = "Wooden cross", name_PL = "Drewniany krzyż", icon = 46, thing = "wooden cross" },
        { name = "Small cross", name_PL = "Mały krzyż", icon = 40, thing = "small cross" },
        { name = "Skull on a slope", name_PL = "Czaszka na zboczu", icon = 174, thing = { "skull", "skull uphill" } },
        { name = "Post", name_PL = "Słupek", icon = 299, thing = "post" },
        { name = "Stone", name_PL = "Kamień", icon = 172, thing = "stone" },
    },
}
