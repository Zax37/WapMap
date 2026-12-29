-- Brushes of level 5. brush/README.md describes the fields.
return include("brushes") {
    tiles = include("level5tiles"),
    groups = {
        stones = { 299, 300, 301, 302, { 306, 316 }, 322, 518, 535 },
        spikes = { { 402, 407 }, 497 },
        roof = { 201, 202, 203, 205, 206, 207, 219, 222 },
        clay = { 201, 202, 203, 205, 206, 208, 209, 217, 218, 220, 222, 224, 225, 245 },
        wood = { { 255, 260 }, 262, 263, 264, 265, 266, 281, 401 },
    },
    brushes = {
        { name = "Stones", name_PL = "Kamienie", icon = 307, paint = 307, use = { "stones" }, sizes = true },
        { name = "Remove", name_PL = "Usuwanie", icon = 301, paint = wmEMPTY, use = { "stones" }, sizes = true },
        { name = "Spikes in the ground", name_PL = "Kolce w ziemi", icon = 405, paint = { 405, 406 },
            use = { "spikes", "stones" }, reach = { 2, 2, 2, 1 } },
        { name = "Roof to walk on", name_PL = "Dach do chodzenia", icon = 203, paint = { 202, 203, 205 },
            use = { "roof" }, reach = { 2, 0, 2, 1 } },
        { name = "Ladder", name_PL = "Drabina", icon = 231, paint = { 231, 516 }, use = { 231, 498, 516 },
            reach = { 0, 2, 0, 2 } },
        { name = "Clay fence", name_PL = "Gliniany mur", icon = 234, paint = { 233, 234, 235, 244 },
            use = { 233, 234, 235, 244 }, reach = { 2, 0, 2, 0 } },
        { name = "Clay bridge", name_PL = "Gliniany most", icon = 526, stamp = {
            { 233, 526, 527, 524, 525, 526, 527, 524, 244 },
            { -9, -9, -9, -9, 528, -9, -9, -9, -9 },
            { -9, -9, -9, -9, 528, -9, -9, -9, -9 },
        } },
        { name = "Clay house", name_PL = "Gliniany dom", icon = 246, stamp = "clayHouse" },
        { name = "Clay tower", name_PL = "Gliniana wieża", icon = 511, stamp = "clayTower" },
        { name = "Wooden house", name_PL = "Drewniany dom", icon = 261, stamp = "woodenHouse" },
        { name = "Wooden house with a door", name_PL = "Drewniany dom z drzwiami", icon = 279, stamp = "woodenDoor" },
        { name = "Invisible ground", name_PL = "Niewidzialne podłoże", icon = 509, paint = 509, reach = 0 },
    },
}
