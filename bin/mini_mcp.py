"""Shared stdio entry point for Codex and Antigravity. No listening port on the desktop.
Uses MiniSkydive's MCP dispatcher and the same runtime.submit_text as /v1/input/text.
"""
import sys,os,asyncio,json,contextlib,re,secrets,tempfile,time
from pathlib import Path
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from mini_core import ROOT,DEFAULT,MODELS,PROVIDERS,PROFILES,InUse,config,health,make_llm,mouse_lock,note,ready,diagnosis
from skydive_agent.mcp_server import SkydiveMCPServer,_read_stdio_lines_windows
CLIENT=sys.argv[1] if len(sys.argv)==2 and sys.argv[1] in ('codex','antigravity','antigravity-app','check') else 'local'
TOOL=json.loads((ROOT/'bin'/'tool.json').read_text(encoding='utf-8'))
GOAL='In this isolated application test, click the blue VERIFY button once. When SUCCESS appears, finish with done. No keyboard input, no other controls.'
def reply(data):
    return {'content':[{'type':'text','text':json.dumps(data,ensure_ascii=False,separators=(',',':'))}],
            'isError':data.get('status') not in ('ready','completed','noop')}
def public_summary(res):
    actions=[a for s in res.get('steps',[]) for a in s.get('actions',[]) if isinstance(a,dict)]
    verbs=[a.get('verb') for a in actions]
    result={'actions':verbs[-20:],'failed_actions':sum(1 for a in actions if not a.get('ok'))}
    def clean(x): return re.sub(r'sk-[a-zA-Z0-9._-]{12,}','[hidden]',str(x).strip())[:850]
    for a in reversed(actions):
        if a.get('verb') in ('say','done'):
            msg=a.get('args',{}).get('text','')
            if msg:
                result['message']=clean(msg)
                break
    if res.get('status')=='paused':
        result['message']=clean((res.get('last_reflection') or {}).get('next_action_plan',''))
    return result
async def run_task(args,client=CLIENT):
    provider=args.get('provider',DEFAULT)
    demo=args.get('test_window',False)
    if not isinstance(demo,bool) or provider not in PROVIDERS or set(args)-set(TOOL['inputSchema']['properties']):
        return {'status':'error','reason':'invalid_parameters'}
    if not isinstance(args.get('goal',''),str): return {'status':'error','reason':'goal_must_be_text'}
    goal=GOAL if demo else args.get('goal','').strip()
    if not goal: return {**health(),'client':client,'provider':provider,'model':MODELS[provider]}
    if not demo and os.environ.get("MINISKYDIVE_CHECK_ONLY")=="1":
        return {'status':'error','reason':'only_isolated_test_allowed'}
    if len(goal)>16000 or re.search(r'\bsk-[a-zA-Z0-9._-]{16,}',goal):
        return {'status':'error','reason':'remove_secrets_or_shorten_goal'}
    if not ready(provider):
        return {'status':'error','provider':provider,'reason':'missing_key','help':'Open API settings in the MiniSkydive launcher.'}
    try: timeout=float(args.get('timeout_s',PROFILES['task_timeout']))
    except (ValueError,TypeError): timeout=-1
    if not 5<=timeout<=240: return {'status':'error','reason':'timeout_between_5_and_240'}
    from skydive_agent.agent.runtime import SkyDiveRuntime
    from skydive_agent.actions.esc_monitor import GlobalEscMonitor
    start=time.monotonic()
    out={'client':client,'provider':provider,'model':MODELS[provider],'test_window':demo,
         'run_id':secrets.token_hex(5),'status':'error','kind':'desktop_task'}
    llm=None
    try:
        with mouse_lock(),tempfile.TemporaryDirectory(prefix='ms-',dir=ROOT/'state') as tmp:
            cfg=config(provider,tmp,demo=demo)
            llm=make_llm(cfg,provider)
            ui=None;rt=None;esc=None
            try:
                kwargs={}
                if demo:
                    from mini_test_window import Demo
                    ui=Demo(provider,MODELS[provider])
                    await ui.start()
                    kwargs.update(frame_provider=ui.frame,executor=ui)
                rt=SkyDiveRuntime(cfg,llm=llm,**kwargs)
                loop=asyncio.get_running_loop()
                active=asyncio.current_task()
                esc=GlobalEscMonitor(loop,lambda _double: active.cancel() if active and not active.done() else None)
                if not esc.start():raise RuntimeError('Unable to initialize Esc monitoring')
                try:
                    result=await asyncio.wait_for(rt.submit_text(goal,source='text',wait=True),timeout=timeout)
                    out.update(status=result.get('status','error'),steps=result.get('total_steps',0))
                    out.update(public_summary(result))
                    if out['status']=='error':out['reason']=llm.problem or diagnosis(result.get('error',''))
                    if demo:
                        out.update(await ui.proof())
                        out.pop('message',None)
                        if not out['verified_click']:
                            out.update(status='error',reason=out.get('reason') or llm.problem or 'no_verified_click')
                finally:
                    esc.stop()
                    esc=None
            finally:
                if esc:esc.stop()
                if ui: await ui.close()
                if rt:await rt.aclose()
                await llm.aclose()
    except InUse:out.update(status='busy',reason='desktop_busy',message='Another MiniSkydive task or floating companion is active. Do not run both at once.')
    except asyncio.CancelledError:out.update(status='stopped',reason='cancelled')
    except TimeoutError:out.update(status='timeout',reason='timeout')
    except Exception as exc:out.update(status='error',reason=(llm.problem if llm else None) or diagnosis(exc),category=type(exc).__name__)
    if llm is not None:out.update(usage=llm.usage,http_status=llm.http_codes)
    out['seconds']=round(time.monotonic()-start,2)
    note(out)
    return out

class Shared(SkydiveMCPServer):
    def __init__(self):
        # Direct screenshot and action primitives are deliberately not exposed.
        super().__init__(dry_run=True)
    async def handle_message(self,msg):
        if msg.get('method')=='tools/list':
            return {'jsonrpc':'2.0','id':msg.get('id'),'result':{'tools':[TOOL]}}
        return await super().handle_message(msg)
    async def handle_tool_call(self,name,arguments):
        if name!='computer_delegate':return reply({'status':'error','reason':'use_computer_delegate'})
        if arguments is not None and not isinstance(arguments,dict):return reply({'status':'error','reason':'arguments_must_be_an_object'})
        return reply(await run_task(arguments or {}))

async def serve(output):
    server=Shared()
    tasks={}
    def write(obj):
        output.write((json.dumps(obj,ensure_ascii=False,separators=(',',':'))+'\n').encode('utf-8'))
        output.flush()
    async def process(msg,rid):
        try:
            response=await server.handle_message(msg)
            if response:
                write(response)
                if msg.get('method') in ('initialize','tools/list') or (msg.get('method')=='tools/call' and not msg.get('params',{}).get('arguments',{}).get('goal') and not msg.get('params',{}).get('arguments',{}).get('test_window')):
                    note({'client':CLIENT,'transport':'stdio','kind':msg['method'],'status':'ready'})
        except Exception as exc:
            write({'jsonrpc':'2.0','id':rid,'error':{'code':-32603,'message':type(exc).__name__}})
        finally: tasks.pop(rid,None)
    async for line in _read_stdio_lines_windows(sys.stdin):
        if not line.strip():continue
        try:
            msg=json.loads(line)
            if not isinstance(msg,dict):raise ValueError()
        except Exception:
            write({'jsonrpc':'2.0','id':None,'error':{'code':-32700,'message':'Parse error'}})
            continue
        rid=msg.get('id')
        if msg.get('method')=='notifications/cancelled':
            q=tasks.get(msg.get('params',{}).get('requestId'))
            if q:q.cancel()
        elif rid is not None:
            if msg.get('method')=='tools/call':
                tasks[rid]=asyncio.create_task(process(msg,rid))
                await asyncio.sleep(0)
            else: await process(msg,rid)
    # A disappearing host must stop any mouse work still in progress.
    if tasks:
        for job in list(tasks.values()): job.cancel()
        await asyncio.gather(*list(tasks.values()),return_exceptions=True)
if __name__=='__main__':
    real_out=sys.stdout.buffer
    with open(os.devnull,'w',encoding='utf-8') as quiet, contextlib.redirect_stdout(quiet),contextlib.redirect_stderr(quiet):
        try:asyncio.run(serve(real_out))
        except (KeyboardInterrupt,BrokenPipeError):pass
