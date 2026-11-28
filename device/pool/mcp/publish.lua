-- Published only to Xiaozhi's on-device MCP plugin. Arrays keep the IPC packet small.
return function(core, labels, endpoint)
  local function word(bytes, index) return string.unpack("<I2",bytes,index) end
  local function dword(bytes, index) return string.unpack("<I4",bytes,index) end

  local function status()
    local base,tank,progress,environment=core.status(),core.tank(),core.tankProgression(),core.enrichment()
    local named=labels and labels.status() or {tank="",fish={}}
    local fish,names={},{}
    local residents,visitors=0,0
    for slot=0,7 do
      local index=33+19*slot
      local id=dword(tank,index)
      local flags=tank:byte(index+10)
      if id~=0 and flags&3==1 then
        if slot<5 then residents=residents+1 else visitors=visitors+1 end
        fish[#fish+1]={slot,id,tank:byte(index+4,index+18)}
        fish[#fish][18]=base:byte(21+6*slot)
        local name=named.fish[tostring(id)]
        if type(name)=="string" and name~="" then names[tostring(slot)]=name end
      end
    end
    return {
      a={dword(base,1),base:byte(96),base:byte(14),residents,visitors,progress:byte(2),progress:byte(3),
        word(tank,20),word(tank,22),progress:byte(4),progress:byte(8),word(progress,9),
        dword(base,5),tank:byte(2),progress:byte(1),tank:byte(5),tank:byte(24)},
      e={word(environment,68),environment:byte(2),environment:byte(3),environment:byte(4),
        environment:byte(9),environment:byte(10),tank:byte(12),environment:byte(67),
        tank:byte(17),tank:byte(18),tank:byte(19),environment:byte(5),environment:byte(6),
        environment:byte(7),environment:byte(8)},
      t=named.tank,f=fish,n=names,
    }
  end
  return function(clear)
    if clear then pcall(ipc.send,endpoint,"close","");return end
    local doc=status()
    local raw=json.encode(doc)
    if #raw>1024 then doc.n=nil;raw=json.encode(doc) end
    if #raw<=1024 then pcall(ipc.send,endpoint,"state",raw) end
  end
end
