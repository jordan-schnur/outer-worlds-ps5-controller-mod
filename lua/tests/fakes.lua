-- Fake UE4SS objects for the wiring tests. Reads of a member an object lacks return the
-- placeholder this UE4SS build returns; assignments are reported to `on_write`.
local F = {}

local placeholder_mt = { __tostring = function() return "TrivialObject: 0000026610D9E9A8" end }
function F.placeholder() return setmetatable({ IsValid = function() return true end }, placeholder_mt) end

-- props: { {name, type}... } declared by the class; super: another fake class.
function F.class(full, props, super, fns)
  local c = {}
  c.IsValid = function() return true end
  c.GetFullName = function() return full end
  c.GetFName = function() return { ToString = function() return (full:match("([^.:/ ]+)$")) end } end
  c.ForEachProperty = function(self, cb)
    for _, p in ipairs(props or {}) do
      if cb({ GetFName = function() return { ToString = function() return p[1] end } end, GetFullName = function() return p[2] .. " /Fake:" .. p[1] end }) then return end
    end
  end
  c.ForEachFunction = function(self, cb)
    for _, n in ipairs(fns or {}) do
      if cb({ GetFName = function() return { ToString = function() return n end } end, GetFullName = function() return "Function /Fake:" .. n end }) then return end
    end
  end
  c.GetSuperStruct = function() return super end
  return c
end

-- opts: path (full name), cls (a fake class), on_write(name, value, obj)
function F.object(data, opts)
  local o
  o = setmetatable({}, {
    __index = function(_, k)
      if k == "IsValid" then return function() return not opts.invalid end end
      if k == "GetClass" then return function() return opts.cls end end
      if k == "GetFullName" then return function() return opts.path end end
      if k == "GetFName" then return function() return { ToString = function() return (opts.path or ""):match("([^.:/ ]+)$") end } end end
      if data[k] ~= nil then return data[k] end
      return F.placeholder()
    end,
    __newindex = function(_, k, v)
      if opts.on_write then opts.on_write(k, v, o) end
      if not opts.reject_writes then data[k] = v end
    end,
  })
  return o
end

return F
