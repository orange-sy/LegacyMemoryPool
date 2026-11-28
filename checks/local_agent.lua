local plugin=dofile("device/pool/mcp/local-agent.lua")
local now,front=4000,true
local key,peer=string.rep("a",64),string.rep("b",24)
local bridge=assert(plugin.new(key,function()return now end,function()return front end))
local poll={key=key,peer=peer,apps={codex=true,dsh=true}}
local prepare=plugin.handlers["self.local_agent.prepare"]
local function request(task,app)
  return prepare({app=app or "codex",task=task},{pool_agent=bridge})
end
local function job() return assert(bridge.poll(poll)).job end
local function readback(lines)
  if type(lines)=="string" then lines={lines} end
  for _,line in ipairs(lines) do bridge.voice("assistant",line) end
  bridge.voice("review-end")
end

assert(not bridge.poll({key="wrong",peer=peer,apps=poll.apps}))
assert(not bridge.poll({key=key,peer="other",apps=poll.apps}))
assert(not job())
assert(not request("检查测试"))
bridge.voice("heard","交给 Codex 检查测试")
assert(not request("检查测试","workbuddy"))
local review=assert(request("检查测试")).readback
assert(not request("改成删除测试"))
bridge.voice("heard","确认执行。")
assert(not job())
readback({"交给 Codex 的任务是：检查测试。","请说确认执行。"})
assert(not job())
bridge.voice("heard","不要确认执行")
assert(not job())
local rewritten=assert(request("检查新的测试")).readback
readback(review)
bridge.voice("heard","确认执行")
assert(not job())
readback(rewritten)
bridge.voice("heard","确认执行！")
local ready=assert(job())
assert(ready.app=="codex" and ready.task=="检查新的测试")
assert(job().id==ready.id)
assert(not bridge.poll({key=key,peer=string.rep("c",24),apps=poll.apps}))
poll.ack=ready.id
assert(not job())
bridge.voice("heard","确认执行。")
assert(not job())

bridge.voice("heard","让 DSH 看看测试")
review=assert(request("看看测试","dsh")).readback
readback(review)
bridge.voice("heard","取消命令")
bridge.voice("heard","确认执行")
assert(not job())
bridge.voice("heard","让 DSH 看看测试")
review=assert(request("看看测试","dsh")).readback
readback(review)
bridge.voice("end")
bridge.voice("heard","确认执行")
assert(not job())
bridge.voice("heard","请让 DSH 看看测试")
review=assert(request("看看测试","dsh")).readback
readback(review)
for _=1,4 do now=now+8000;assert(not job()) end
bridge.voice("heard","确认执行")
assert(not job())
front=false
bridge.voice("heard","让 DSH 看看测试")
assert(not request("看看测试","dsh"))
print("Local agent passed readback, separate word-for-word confirmation, cancellation, expiry, foreground, app and peer binding.")
