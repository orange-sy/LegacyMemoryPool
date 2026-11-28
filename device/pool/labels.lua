return function(core,dir,override)
  local path=dir.."/pool-labels-"
  local labels={revision=0,tank="",fish={},presets={}}
  local function load(raw)
    if raw and #raw<=26000 then
      local ok,old=pcall(json.decode,raw)
      if ok and type(old)=="table" and type(old.revision)=="number" and old.revision>labels.revision and
          type(old.tank)=="string" and type(old.fish)=="table" and type(old.presets)=="table" then labels=old end
    end
  end
  for i=0,1 do load(file.getcontents(path..i)) end
  load(override)
  local function status()return labels end
  local function write(document)
    local raw=json.encode(document)
    local slot=path..(document.revision%2)
    return #raw<=26000 and file.putcontents(slot,raw) and file.getcontents(slot)==raw
  end
  local function export()
    local snapshot={tank=labels.tank,fish={},presets=labels.presets}
    for key,name in pairs(labels.fish) do
      local id=tonumber(key)
      if id and id%1==0 and core.canName(id)==1 then snapshot.fish[key]=name end
    end
    return snapshot
  end
  local function prepare(replacement)
    if replacement==nil then return {revision=labels.revision+1,tank="",fish={},presets={}} end
    if type(replacement)~="table" or type(replacement.tank)~="string" or core.validLabel(replacement.tank)~=1
        or type(replacement.fish)~="table" or type(replacement.presets)~="table" then return end
    local nextLabels={revision=labels.revision+1,tank=replacement.tank,fish={},presets={}}
    for _,kind in ipairs({"fish","presets"}) do
      for key,name in pairs(replacement[kind]) do
        local id=tonumber(key)
        if not id or id%1~=0 or id<1 or id>0xffffffff or type(name)~="string" or
            core.validLabel(name)~=1 or (kind=="fish" and core.canNameStaged(id)~=1) or
            (kind=="presets" and id>4) then return end
        nextLabels[kind][tostring(id&0xffffffff)]=name
      end
    end
    return nextLabels
  end
  local function request(doc)
    if doc.action=="status" then return labels end
    local kind,id,name=doc.kind,doc.id,doc.name
    if doc.action~="set" or type(name)~="string" or core.validLabel(name)~=1 then return end
    if kind=="fish" or kind=="preset" then
      if type(id)~="number" or id%1~=0 or id<1 or id>0xffffffff or
        (kind=="fish" and core.canName(id)~=1) or (kind=="preset" and id>4) then return end
      id=id&0xffffffff
    elseif kind~="tank" then return end
    local changed={revision=labels.revision+1,tank=labels.tank,fish={},presets={}}
    for key,value in pairs(labels.fish) do
      local fishId=tonumber(key)
      if fishId and fishId%1==0 and core.canName(fishId)==1 then changed.fish[tostring(fishId&0xffffffff)]=value end
    end
    for key,value in pairs(labels.presets) do changed.presets[tostring(key)]=value end
    if kind=="tank" then changed.tank=name
    else
      local target=kind=="fish" and changed.fish or changed.presets
      target[tostring(id)]=name~="" and name or nil
    end
    if not write(changed) then
      return nil,"503 Service Unavailable"
    end
    labels=changed
    return labels
  end
  return {request=request,status=status,export=export,prepare=prepare,
          adopt=function(document)labels=document end,flush=function()return write(labels) end}
end
