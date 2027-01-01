return include("chains") {
    layer = "MEDIEVAL-TILES-1", tiles = include("medievaltiles"), scenery = include("scenery"), near = 5, reach = 40, split = { w = 15 },
    brushes = {
        { name = "Ground", name_PL = "Ziemia", icon = 29, ground = "g" },
        { name = "White rocks", name_PL = "Białe skały", icon = 1061, ground = "w", flat = true },
        { name = "Tree", name_PL = "Drzewo", icon = 200, thing = "tree" },
        { name = "Berry tree on white rocks", name_PL = "Drzewko z owocami na białych skałach", icon = 996,
            thing = { "berry tree", "berry tree 2", "berry tree 3" },
        },
        {
            name = "Berry tree at the lower edge", name_PL = "Drzewko z owocami przy dolnej krawędzi", icon = 996,
            thing = { "berry crown", "berry crown 2" },
        },
        { name = "Big stone", name_PL = "Duży kamień", icon = 142, thing = "big stone" },
        { name = "Small stone", name_PL = "Mały kamień", icon = 129, thing = "small stone" },
        { name = "Stones in the grass", name_PL = "Kamienie w trawie", icon = 330, thing = "bare stones" },
        {
            name = "Rock pillar under ground", name_PL = "Filar ze skał pod ziemią", icon = 387,
            thing = { "pillar", "pillar with a foot", "pillar on a way up" },
        },
        { name = "Vine", name_PL = "Pnącze", icon = 22, thing = { "vine", "other vine", "vine 3" } },
        { name = "Sharpened trunk", name_PL = "Zaostrzony pień", icon = 830, thing = { "trunk", "trunk 2", "trunk 3" } },
        {
            name = "Branch on a trunk", name_PL = "Gałąź na pniu", icon = 858, twig = true, picture = {
                width = 6,
                844, 845, 846, 847, 848, -2,
                887, 855, 856, 857, 858, 859,
                844, 845, 869, 870, 871, 872,
            },
        },
    },
}
