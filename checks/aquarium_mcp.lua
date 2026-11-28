local received,wire,now,packet=nil,nil,1000,nil
local ipc={
  listen=function(endpoint,handler)assert(endpoint=="pool-aquarium-mcp");received=handler end,
  send=function(endpoint,topic,raw)assert(endpoint=="pool-aquarium-mcp");received(topic,raw);return true end,
}
local reference={
  species={{name="布尔灯鱼",rarity=0,region=0,affinity=1,habit="在浅水巡游。"}},
  decor={"浅砂底","浅滩碎礁","细叶海草"},
  frequencies={"空槽","静默频段"},
  research={{"采样镜"},{"鱼语"},{"常驻扩列 I"}},
  guide={overview={"单缸鱼类养成。"}},
}
local vendor={
  ipc=ipc,millis=function()return now end,file={getcontents=function()return "reference" end},
  sjson={decode=function(raw)if raw=="reference" then return reference end assert(raw=="snapshot");return wire end},
}
setmetatable(vendor,{__index=_G})
local plugin=assert(loadfile("device/pool/mcp/aquarium.lua","t",vendor))()
plugin.init()
assert(#plugin.tools==2 and plugin.tools[1].annotations.readOnlyHint)
local status=plugin.handlers["self.aquarium.get_status"]
local guide=plugin.handlers["self.aquarium.get_guide"]
assert(status({})==false)
local base=string.pack("<I4I4",18,1)..string.rep("\0",223)
local function set(bytes,i,values)return bytes:sub(1,i-1)..values..bytes:sub(i+#values) end
base=set(base,96,string.char(2))
base=set(base,21,string.char(2))
local tank=string.rep("\0",184)
tank=set(tank,20,string.pack("<I2I2",50,6))
tank=set(tank,17,string.char(0,1,2))
local fish=string.pack("<I4",123)..string.char(0,4,75,78,42,1,1,55,52,35,89,80,25,55,61)
tank=set(tank,33,fish)
local visitor=string.pack("<I4",124)..fish:sub(5)
tank=set(tank,33+5*19,visitor)
local progress=string.char(0,3,1,2,0,0,0,8)..string.pack("<I2",125)
local env=string.char(24,55,66,21,9,0,0,0,2,5)..string.rep("\0",56)..string.char(12)..string.pack("<I2",244)
local game={
  ipc=ipc,json={encode=function(doc)wire=doc;packet=doc;return "snapshot" end},
}
setmetatable(game,{__index=_G})
local source=assert(loadfile("device/pool/mcp/publish.lua","t",game))()
local out=source({status=function()return base end,tank=function()return tank end,
  tankProgression=function()return progress end,enrichment=function()return env end},
  {status=function()return {tank="观测站",fish={["123"]="小布"}} end},"pool-aquarium-mcp")
out()
local live=status({section="all"})
assert(live.tank_name=="观测站" and live.total_fish==2 and live.resident_fish==1 and live.visitor_fish==1)
assert(live.fish[1].name=="小布" and live.fish[1].state=="受惊" and live.fish[1].shiny)
assert(live.fish[1].satiety==78 and live.fish[1].affinity==42 and live.fish[1].habitat_fit==80)
assert(live.fish[2].kind=="来访鱼" and live.environment.temperature_c==24.4)
assert(live.progress.samples==18 and live.progress.storage_capacity==50 and live.progress.stored_fish==6)
assert(live.progress.unlocked_research[1]=="采样镜" and live.progress.samples_per_minute==1.25)
assert(guide({}).game=="遗忘内存池" and guide({topic="species",species="布尔灯鱼"}).habit=="在浅水巡游。")
assert(guide({topic="bogus"})==false)
now=9000;assert(status({})==false)
out();assert(status({}).total_fish==2)
out(true);assert(status({})==false)
print("MCP game publisher and tool schemas verified: statuses, species guide, stale state, app closure.")
