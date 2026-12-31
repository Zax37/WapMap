-- Brushes of level 1. brush/README.md describes the fields.
return include("brushes") {
    terrain = {
        single = true, -- a wall is made of whole tiles: only its upper left corner matters
        floors = { s = { walls = true, tall = true } }, -- spikes
        tiles = {
            ["...."] = { { "<r*_ss", 320 }, { "_ss", 326 }, -2 },
            ["rrrr"] = { 12 }, ["rr.."] = { 12 }, ["rrr."] = { 12 }, ["rr.r"] = { 12 },
            ["r.r."] = { { "_rs", 319 }, 308 },
            ["r..."] = { 308 },
            ["r.rr"] = { 309 },
            ["...r"] = { 303 },
            ["..rr"] = { { ">*.", 305 }, 304 },
            ["..r."] = { 307 },
            [".rrr"] = { 74 },
            [".r.r"] = { { "_s*", 321 }, 302 },
            [".r.."] = { 920 },
            ["r.rs"] = { 322, 328 }, ["..ss"] = { { "<r*", 323 }, 327 }, [".rsr"] = { 925 },
        },
        also = {
            ["rr??"] = { 926 }, ["r???"] = { 922 },
            ["r.r."] = { 401 }, ["r.rr"] = { 403 }, ["..rr"] = { 404, 407 }, [".r.r"] = { 406 }, [".rrr"] = { 408 }, -- doors
        },
    },
    brushes = {
        { name = "Wall", name_PL = "Ściana", icon = 12, fill = "r",
            decorations = { "LEVEL_ARROWSIGN", "LEVEL_BIGPUDDLE", "LEVEL_FLOORCELL", "LEVEL_LITTLEPUDDLE", "LEVEL_SKULL", "LEVEL_TORCH", "LEVEL_WEB" } },
        { name = "Spikes in a floor", name_PL = "Kolce w podłodze", icon = 323, pit = "s" },
        { name = "Platform", name_PL = "Platforma", icon = 332, line = { 331, 332, 334, across = true } },
        { name = "Ladder", name_PL = "Drabina", icon = 311, line = { 310, 311, 312 } },
        { name = "Column", name_PL = "Kolumna", icon = 934, line = { 933, 934, {}, foot = { [304] = 935, [305] = 935 }, spans = true },
            decorations = { "LEVEL_ARCHESFRONT" } },
        { name = "Window in a wall", name_PL = "Okno w ścianie", icon = 926, stamp = { { 926 } }, exact = true,
            decorations = { "LEVEL_TORCH" } },
        { name = "Block", name_PL = "Klocek", icon = 313, stamp = { { 313 } } },
        { name = "Door on the left", name_PL = "Drzwi po lewej", icon = 402, stamp = { { 401, 402 }, { 403, 404 } }, exact = true },
        { name = "Door on the right", name_PL = "Drzwi po prawej", icon = 405, stamp = { { 405, 406 }, { 407, 408 } }, exact = true },
    },
}
