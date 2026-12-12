-- Read-only value dumper for the probe: names, types and values, recursing into
-- structs, arrays and maps under depth, item and byte caps. It never writes to the game.
-- How a struct exposes its fields in Lua is unconfirmed, so several routes are tried and
-- the one that worked is written into the report.
local names = require("ow2ds.names")
local is_real = require("ow2ds.game").is_real

local M = {}

-- Property types handled by name; any other type word falls back to looking at the value.
local OBJECT_TYPES = { ObjectProperty = true, ObjectPtrProperty = true, WeakObjectProperty = true, LazyObjectProperty = true, ClassProperty = true, InterfaceProperty = true }
local KNOWN = { ArrayProperty = true, MapProperty = true, StructProperty = true, SoftObjectProperty = true, SoftClassProperty = true }


-- Names tried on a struct whose layout cannot be reflected: everything this mod knows about.
local function hint_fields()
  local out, seen = {}, {}
  local function add(list) for _, n in ipairs(list) do if not seen[n] then seen[n] = true; out[#out + 1] = n end end end
  add(names.recon.profile_fields); add(names.recon.profile_arrays); add(names.recon.profile_scalars_extra)
  add(names.recon.profile_struct_fields); add(names.recon.lightbar_fields)
  add{ "DefaultColour", "R", "G", "B", "A", "Key", "Value" }
  return out
end

function M.new(g, budget, opts)
  opts = opts or {}
  local max_depth = opts.max_depth or 5
  local max_items = opts.max_items or 40
  local D = {}
  local hints = hint_fields()

  local function out(indent, s) return budget:add(string.rep("  ", indent) .. s) end

  local function type_of(p)
    local fn = g.safe("property full name", function() return p:GetFullName() end)
    return type(fn) == "string" and fn:match("^(%S+)") or "?"
  end
  D.type_of = type_of

  local function full_name(o) return g.text(g.safe("GetFullName", function() return o:GetFullName() end)) end
  D.full_name = full_name

  local function class_name(o) return g.text(g.safe("class name", function() return o:GetClass():GetFName():ToString() end)) end
  D.class_name = class_name

  local function is_object(v)
    if type(v) ~= "userdata" and type(v) ~= "table" then return false end
    return g.safe("GetClass", function() return v:GetClass() end) ~= nil
  end

  -- A member counts only if it is a function: on a UObject, reading a member it lacks gives
  -- the non-nil placeholder, which would otherwise make every object look like a container.
  local function has_methods(v, ...)
    for _, name in ipairs{ ... } do
      local ok, m = pcall(function() return v[name] end)
      if not ok or type(m) ~= "function" then return false end
    end
    return true
  end

  local function prim(v)
    local t = type(v)
    if t == "string" then return ("%q"):format(v) end
    if t == "number" or t == "boolean" then return tostring(v) end
    return nil
  end

  -- Lists (name, value) for a struct, from the first route that works.
  local function struct_fields(v, p)
    local fields, how = {}, nil
    local function from_names(list, route)
      for _, n in ipairs(list) do
        local ok, val = pcall(function() return v[n] end)
        val = ok and g.unwrap(val) or nil
        if is_real(val) then fields[#fields + 1] = { n, val } end
      end
      if #fields > 0 then how = route end
    end
    local reflected = {}
    local function collect(ustruct)
      local n = 0
      pcall(function()
        ustruct:ForEachProperty(function(sp)
          local nm = g.text(g.safe("struct property name", function() return sp:GetFName():ToString() end))
          if nm then reflected[#reflected + 1] = nm; n = n + 1 end
        end)
      end)
      return n
    end
    if p ~= nil then
      local ok, st = pcall(function() return p:GetStruct() end)
      if ok and st ~= nil and collect(st) > 0 then from_names(reflected, "property:GetStruct") end
    end
    if #fields == 0 then
      reflected = {}
      if collect(v) > 0 then from_names(reflected, "struct:ForEachProperty") end
    end
    if #fields == 0 then from_names(hints, "known field names (struct layout not reflectable)") end
    return fields, how
  end

  local dump_object

  -- ctx.prop is the Property when known; ctx.type its type word; nil inside containers.
  local function value(label, v, ctx, depth, indent, follow, seen)
    if budget:exhausted() then return end
    ctx = ctx or {}
    local ptype = ctx.type
    local pv = prim(v)
    if pv then out(indent, label .. " = " .. pv); return end
    -- Invalid objects stay: an unloaded reference is information. Only nil and the placeholder are absent.
    if not is_real(v, true) then out(indent, label .. " = <absent>"); return end

    if ptype == "SoftObjectProperty" or ptype == "SoftClassProperty" then
      local path, how = g.soft_path(v)
      out(indent, ("%s = soft %s (read via %s)"):format(label, tostring(path), tostring(how)))
      return
    end
    if ptype == "ArrayProperty" or (not KNOWN[ptype] and not OBJECT_TYPES[ptype] and has_methods(v, "ForEach", "GetArrayNum")) then
      local n = g.safe("array length", function() return #v end)
      out(indent, ("%s = array of %s"):format(label, tostring(n)))
      if depth >= max_depth then return end
      local count = 0
      pcall(function()
        v:ForEach(function(i, elem)
          count = count + 1
          if count > max_items or budget:exhausted() then return true end
          value("[" .. tostring(i) .. "]", g.unwrap(elem), nil, depth + 1, indent + 1, follow, seen)
        end)
      end)
      return
    end
    if ptype == "MapProperty" or (not KNOWN[ptype] and not OBJECT_TYPES[ptype] and has_methods(v, "ForEach", "Contains")) then
      local n = g.safe("map length", function() return #v end)
      out(indent, ("%s = map of %s"):format(label, tostring(n)))
      if depth >= max_depth then return end
      local count = 0
      pcall(function()
        v:ForEach(function(k, e)
          count = count + 1
          if count > max_items or budget:exhausted() then return true end
          local key = g.unwrap(k)
          local ktext = prim(key) or (is_object(key) and full_name(key)) or g.text(key)
          value("[" .. tostring(ktext) .. "]", g.unwrap(e), nil, depth + 1, indent + 1, follow, seen)
        end)
      end)
      return
    end
    if is_object(v) then
      local fn = full_name(v)
      out(indent, ("%s = object %s%s"):format(label, tostring(fn), g.valid(v) and "" or " (invalid or not loaded)"))
      if follow and depth < max_depth and fn and not seen[fn] then
        seen[fn] = true
        dump_object(v, indent + 1, { depth = depth + 1, follow = false, seen = seen })
      end
      return
    end
    -- Anything left is an FName, FString, enum value or struct.
    local s = g.safe("ToString", function() return v:ToString() end)
    if type(s) == "string" and ptype ~= "StructProperty" then out(indent, label .. " = " .. ("%q"):format(s)); return end
    if depth >= max_depth then out(indent, label .. " = " .. tostring(g.text(v)) .. " (depth cap)"); return end
    local fields, how = struct_fields(v, ctx.prop)
    if #fields == 0 then out(indent, label .. " = " .. tostring(g.text(v))); return end
    out(indent, ("%s = struct (fields via %s)"):format(label, tostring(how)))
    for _, f in ipairs(fields) do value(f[1], f[2], nil, depth + 1, indent + 1, follow, seen) end
  end
  D.value = value

  -- Every property of obj's own class (and supers when `supers`), optionally name-filtered.
  -- Reads go through g.prop so absent values show as such and the placeholder never prints.
  function dump_object(obj, indent, o)
    o = o or {}
    local seen = o.seen or {}
    local cls = g.safe("GetClass", function() return obj:GetClass() end)
    if cls == nil then out(indent, "<no class>"); return end
    local chain, c, guard = {}, cls, 0
    while c ~= nil and guard < 32 do
      guard = guard + 1
      chain[#chain + 1] = c
      if not o.supers then break end
      local sup = g.safe("GetSuperStruct", function() return c:GetSuperStruct() end)
      if sup == nil or not g.valid(sup) then break end
      c = sup
    end
    if o.classes then chain = o.classes end
    for _, k in ipairs(chain) do
      pcall(function()
        k:ForEachProperty(function(p)
          if budget:exhausted() then return true end
          local nm = g.text(g.safe("property name", function() return p:GetFName():ToString() end))
          if nm and (not o.filter or o.filter(nm)) then
            value(nm, g.prop(obj, nm, true), { prop = p, type = type_of(p) }, o.depth or 1, indent, o.follow, seen)
          end
        end)
      end)
    end
  end
  D.object = dump_object

  -- Class names from obj's class up to (and including) a stop class, or the root.
  function D.class_chain(obj, stop_names)
    local chain = {}
    local c = g.safe("GetClass", function() return obj:GetClass() end)
    local guard = 0
    while c ~= nil and guard < 32 do
      guard = guard + 1
      local nm = g.text(g.safe("class name", function() return c:GetFName():ToString() end))
      chain[#chain + 1] = { name = nm or "?", cls = c }
      if nm and stop_names[nm] then break end
      local sup = g.safe("GetSuperStruct", function() return c:GetSuperStruct() end)
      if sup == nil or not g.valid(sup) then break end
      c = sup
    end
    return chain
  end

  return D
end

return M
