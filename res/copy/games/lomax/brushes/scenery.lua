-- For the select button: what the objects of Lomax hold on to, see brush/lib/riders.lua. The game tells a kind by its first four letters.
local function set(names)
    local result = {}
    for name in names:gmatch("%S+") do result[name] = true end
    return result
end

return {
    tile = 16, sign = 4,
    stays = set [[
        Musi Scro Zoom Forc Time Lock Para Geld Ufos Bird Ball Boul
        Wate Whal Shar Viss Blow Bubb Boot Trir Mast Kipp Coff Tonn
        Mega Frag Turm Cloc Airs Buzz Maja Drac Evil Onmo Obst EndS
    ]],
    over = { Gene = 80, Magi = 224, Star = 128, Fini = 128, Loro = 128 },
    on = { Sees = 16 },
    hangs = { Rope = 32, Mone = 16 },
    reach = { Flow = 1, Mind = 1, Swin = -1, Pinb = -1 },
    links = { Gene = true },
}
