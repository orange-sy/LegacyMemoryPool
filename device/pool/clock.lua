return function(core,fs,rtc,zonePath)
  local exported,at,fromRTC,lastRead
  local function valid(value,min,max)
    return type(value)=="number" and value%1==0 and value>=min and value<=max
  end
  local function readZone()
    local value=fs.getcontents(zonePath)
    if type(value)=="string" and #value<=8 then
      local zone=tonumber(value)
      if valid(zone,-720,840) then return zone end
    end
  end
  local zone=readZone()
  local function epochNow()
    return exported and exported+(((core.millis()-at)&0xffffffff)//1000)
  end
  local function readRTC()
    local epoch=rtc and rtc.get and rtc.get()
    if valid(epoch,1600000000,4294967295) then return epoch end
  end
  local function apply(epoch,from)
    exported,at,fromRTC=epoch,core.millis(),from
    if zone then core.clock(epoch,zone) else core.utc(epoch) end
  end
  local function status()
    return {epoch=epochNow(),zone=zone,configured=zone~=nil,rtc=readRTC()}
  end
  local function tick()
    local now=core.millis()
    local interval=exported and 60000 or 3000
    if lastRead and ((now-lastRead)&0xffffffff)<interval then return end
    lastRead=now
    local epoch=readRTC()
    if epoch and (not exported or (fromRTC and math.abs(epoch-epochNow())>=2)) then apply(epoch,true) end
    -- Rebase the Lua clock before the 32-bit uptime counter can wrap.
    if at and ((now-at)&0xffffffff)>=86400000 then exported,at=epochNow(),now end
  end
  local function sync(epoch,offset,onlyUnset)
    if not valid(epoch,1600000000,4294967295) or not valid(offset,-720,840) then return end
    if onlyUnset and zone~=nil then return status() end
    if zone~=offset and not fs.putcontents(zonePath,tostring(offset)) then
      local info=status()
      info.state="save-failed"
      return info
    end
    zone=offset
    apply(epoch,false)
    return status()
  end
  tick()
  return {tick=tick,status=status,sync=sync,epoch=epochNow}
end
