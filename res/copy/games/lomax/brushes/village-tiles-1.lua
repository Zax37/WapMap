return include("chains") {
    layer = "VILLAGE-TILES-1", tiles = include("villagetiles"), scenery = include("scenery"), near = 12, reach = 60, spans = "c",
    brushes = {
        { name = "Ground", name_PL = "Ziemia", icon = 199, ground = "g" },
        { name = "Clouds", name_PL = "Chmury", icon = 395, ground = "c", below = 4 },
        { name = "Tall tree", name_PL = "Wysokie drzewo", icon = 31, thing = { "tall tree", "other tree" } },
        { name = "Palm", name_PL = "Palma", icon = 90, thing = { "palm", "small palm" } },
        { name = "Bush", name_PL = "Krzak", icon = 173, thing = "bush" },
        { name = "Small bush", name_PL = "Mały krzak", icon = 244, thing = "small bush" },
        { name = "Tower", name_PL = "Wieża", icon = 25, thing = "tower" },
    },
}
