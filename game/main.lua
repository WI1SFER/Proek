-- main.lua — вся игровая логика Boulderlike.
--
-- Ядро предоставляет таблицу `core` с доступом к сетке, игроку и счётчикам.
-- Никаких правил в C нет: всё, что ниже, — это игра.
--
-- Обход сетки: снизу вверх, справа налево (классический порядок Boulder Dash).

-- ---------------------------------------------------------------- константы
local EMPTY     = 0
local DIRT      = 1
local WALL      = 2
local BOULDER   = 3
local DIAMOND   = 4
local AMOEBA    = 5
local FIREFLY   = 6
local BUTTERFLY = 7
local EXIT_CLOSED = 8
local EXIT_OPEN   = 9
local PLAYER    = 10

local GS_PLAYING = 0
local GS_WIN     = 1
local GS_LOSE    = 2
local GS_DEAD    = 3

-- ---------------------------------------------------------------- состояние
local tick_count = 0
local amoeba_alive = false
local diamonds_collected = 0

local function in_bounds(x, y)
    return x >= 0 and y >= 0 and x < core.grid_w() and y < core.grid_h()
end

local function get(x, y)
    if not in_bounds(x, y) then return WALL end
    return core.grid_get(x, y)
end

local function set(x, y, t)
    if in_bounds(x, y) then core.grid_set(x, y, t) end
end

local function is_falling(t)
    return t == BOULDER or t == DIAMOND
end

local function can_fall_into(t)
    return t == EMPTY or t == AMOEBA or t == FIREFLY or t == BUTTERFLY
end

-- ---------------------------------------------------------------- падение
-- Камень или алмаз падает, если под ним пусто. Если под ним другой
-- камень/алмаз, а под тем — пусто и сбоку свободно, он скатывается.
local function try_fall(x, y)
    local t = get(x, y)
    if not is_falling(t) then return false end

    local below = get(x, y + 1)
    if can_fall_into(below) then
        set(x, y, EMPTY)
        set(x, y + 1, t)
        return true
    end

    if is_falling(below) then
        -- скатывание влево
        if get(x - 1, y) == EMPTY and get(x - 1, y + 1) == EMPTY then
            set(x, y, EMPTY)
            set(x - 1, y + 1, t)
            return true
        end
        -- скатывание вправо
        if get(x + 1, y) == EMPTY and get(x + 1, y + 1) == EMPTY then
            set(x, y, EMPTY)
            set(x + 1, y + 1, t)
            return true
        end
    end
    return false
end

-- ---------------------------------------------------------------- амёба
-- Амёба растёт в пустые клетки, если рядом есть земля. Если амёба
-- окружена камнями — превращается в алмазы.
local function amoeba_step()
    local w, h = core.grid_w(), core.grid_h()
    local grew = false
    local blocked = true

    for y = h - 1, 0, -1 do
        for x = w - 1, 0, -1 do
            if get(x, y) == AMOEBA then
                local neighbours = {
                    {x - 1, y}, {x + 1, y}, {x, y - 1}, {x, y + 1}
                }
                for _, n in ipairs(neighbours) do
                    local nx, ny = n[1], n[2]
                    if in_bounds(nx, ny) then
                        local nt = get(nx, ny)
                        if nt == EMPTY then
                            blocked = false
                            -- растёт с вероятностью 1/4 за тик
                            if core.rand(4) == 0 then
                                set(nx, ny, AMOEBA)
                                grew = true
                            end
                        elseif nt == DIRT then
                            blocked = false
                        end
                    end
                end
            end
        end
    end

    if blocked then
        -- превращение в алмазы
        for y = h - 1, 0, -1 do
            for x = w - 1, 0, -1 do
                if get(x, y) == AMOEBA then
                    set(x, y, DIAMOND)
                end
            end
        end
        amoeba_alive = false
    end
    return grew
end

-- ---------------------------------------------------------------- враги
-- Светляк и бабочка ходят по периметру препятствий.
--
-- Направление хранится в списке врагов, а не по ключу клетки: при обходе
-- снизу вверх враг, ушедший влево, попадает в ещё не обработанную клетку,
-- ключ терялся, и он разворачивался сам в себя — дёргался на месте.
local enemies = nil

local function enemy_dirs(t)
    if t == FIREFLY then
        return {{0,-1},{1,0},{0,1},{-1,0}}   -- против часовой
    end
    return {{0,1},{-1,0},{0,-1},{1,0}}       -- по часовой
end

-- Собрать врагов с карты при первом шаге и после рестарта.
local function enemy_scan()
    local w, h = core.grid_w(), core.grid_h()
    local list = {}

    for y = h - 1, 0, -1 do
        for x = w - 1, 0, -1 do
            local t = get(x, y)
            if t == FIREFLY or t == BUTTERFLY then
                list[#list + 1] = { x = x, y = y, t = t, dir = 1 }
            end
        end
    end
    enemies = list
end

local function enemy_step()
    if not enemies then enemy_scan() end

    local moved = false

    for _, e in ipairs(enemies) do
        -- Враг мог погибнуть (в будущем) или сдвинуться — сверяемся с картой.
        if get(e.x, e.y) == e.t then
            local dirs = enemy_dirs(e.t)
            local chosen = nil

            -- Сначала пробуем прежнее направление, потом поворот по часовой.
            -- Разворот на 180° — только крайний случай: без него враг в
            -- тупике замирает навсегда.
            local back = (e.dir - 1 + 2) % 4 + 1
            for k = 0, 3 do
                local idx = (e.dir - 1 + k) % 4 + 1
                if idx ~= back then
                    local d = dirs[idx]
                    local nt = get(e.x + d[1], e.y + d[2])
                    if nt == EMPTY or nt == DIRT then
                        chosen = { d[1], d[2], idx }
                        break
                    end
                end
            end
            if not chosen then
                local d = dirs[back]
                local nt = get(e.x + d[1], e.y + d[2])
                if nt == EMPTY or nt == DIRT then
                    chosen = { d[1], d[2], back }
                end
            end

            if chosen then
                local nx, ny = e.x + chosen[1], e.y + chosen[2]
                local px, py = core.player_get()

                -- Враг наступает на игрока — смерть. Раньше он просто
                -- вставал в его клетку, и ничего не происходило.
                if nx == px and ny == py then
                    core.status_set(GS_DEAD)
                    return true
                end

                set(e.x, e.y, EMPTY)
                set(nx, ny, e.t)
                e.x, e.y, e.dir = nx, ny, chosen[3]
                moved = true
            end
        end
    end
    return moved
end

-- ---------------------------------------------------------------- игрок
local function move_player(dx, dy)
    if dx == 0 and dy == 0 then return false end
    local px, py = core.player_get()
    local nx, ny = px + dx, py + dy
    local target = get(nx, ny)

    if target == WALL then return false end

    -- Алмаз подбирается входом, а не толканием: иначе игрок не может
    -- взять алмаз, упёршийся в стену.
    if target == DIAMOND then
        diamonds_collected = diamonds_collected + 1
        core.collected_set(diamonds_collected)
        core.score_add(10)
        set(nx, ny, EMPTY)
        core.player_set(nx, ny)
        return true
    end

    -- Камни толкаются, если за ними свободно.
    if target == BOULDER then
        local bx, by = nx + dx, ny + dy
        local beyond = get(bx, by)
        if beyond ~= EMPTY and beyond ~= DIRT then
            return false
        end
        set(nx, ny, EMPTY)
        set(bx, by, target)
    end

    if target == DIRT then
        set(nx, ny, EMPTY)
    elseif target == EXIT_CLOSED then
        -- выход закрыт, пройти нельзя
        return false
    elseif target == EXIT_OPEN then
        core.status_set(GS_WIN)
        core.score_add(100)
        core.player_set(nx, ny)
        return true
    elseif target == FIREFLY or target == BUTTERFLY then
        core.status_set(GS_DEAD)
        core.player_set(nx, ny)
        return true
    end

    core.player_set(nx, ny)
    return true
end

-- ---------------------------------------------------------------- выход
local function update_exit()
    local need = core.needed()
    local got = core.collected()
    if need > 0 and got >= need then
        core.exit_set(true)
    end
end

-- ---------------------------------------------------------------- смерть
local function check_crush()
    local px, py = core.player_get()
    -- Камень убивает, только если физика уронила его прямо в клетку игрока.
    -- Камень, который просто лежит над головой, не опасен: иначе под ним
    -- нельзя было бы пройти.
    if is_falling(get(px, py)) then
        core.status_set(GS_DEAD)
        return true
    end
    return false
end

-- ---------------------------------------------------------------- сброс
-- Вызывается ядром при загрузке уровня и при рестарте. Без этого
-- переменные Lua переживают рестарт, и счётчики «всплывают» обратно.
function reset()
    tick_count = 0
    amoeba_alive = false
    diamonds_collected = 0
    enemies = nil
end

-- ---------------------------------------------------------------- шаг
function step(actions)
    if tick_count == 0 then
        -- проверить, есть ли амёба на карте
        for y = 0, core.grid_h() - 1 do
            for x = 0, core.grid_w() - 1 do
                if core.grid_get(x, y) == AMOEBA then amoeba_alive = true end
            end
        end
    end
    tick_count = tick_count + 1

    local dx, dy = 0, 0
    for _, a in ipairs(actions) do
        if a == 1 then dy = -1
        elseif a == 2 then dy = 1
        elseif a == 3 then dx = -1
        elseif a == 4 then dx = 1 end
    end

    -- движение игрока
    if dx ~= 0 or dy ~= 0 then
        move_player(dx, dy)
    end

    -- физика: снизу вверх, справа налево
    local w, h = core.grid_w(), core.grid_h()
    for y = h - 2, 0, -1 do
        for x = w - 1, 0, -1 do
            try_fall(x, y)
        end
    end

    -- амёба
    if amoeba_alive then amoeba_step() end

    -- враги
    enemy_step()

    -- проверки: завершённое состояние не перезаписывается
    if core.status_get() == GS_PLAYING then
        check_crush()
    end
    update_exit()

    -- таймер
    if tick_count % 20 == 0 and core.status_get() == GS_PLAYING then
        local t = core.time_left()
        t = t - 1
        core.time_set(t)
        if t <= 0 then core.status_set(GS_LOSE) end
    end

    return true
end
