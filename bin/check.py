"""MiniSkydive diagnostic: an optional visual test costs a small amount of API usage."""
import json, subprocess,sys,os,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def check(provider):
    proc=subprocess.Popen([str(ROOT/'bin/MiniBridge.exe'),'check'],
        stdin=subprocess.PIPE,stdout=subprocess.PIPE,cwd=ROOT/'runtime',creationflags=subprocess.CREATE_NO_WINDOW)
    try:
        def send(k,method,**params):
            obj={'jsonrpc':'2.0','method':method,'params':params}
            if k is not None:obj['id']=k
            proc.stdin.write((json.dumps(obj)+'\n').encode('utf8'));proc.stdin.flush()
            if k is None:return
            data=proc.stdout.readline()
            if not data:raise RuntimeError('MCP stdio process stopped')
            result=json.loads(data)
            if 'error' in result: raise RuntimeError(result['error'])
            return result['result']
        init=send(1,'initialize',protocolVersion='2025-06-18',capabilities={},clientInfo={'name':'MiniSkydive check','version':'1'})
        send(None,'notifications/initialized')
        tools=send(2,'tools/list')
        assert init['serverInfo']['name']=='skydive-computer-use'
        assert [t['name'] for t in tools['tools']]==['computer_delegate']
        args={} if provider=='health' else {'test_window':True,'provider':provider,'timeout_s':75}
        res=send(3,'tools/call',name='computer_delegate',arguments=args)
        data=json.loads(res['content'][0]['text'])
        print(json.dumps(data,ensure_ascii=False),flush=True)
        return not res.get('isError',False) and (provider=='health' or data.get('verified_click'))
    finally:
        proc.stdin.close()
        try:proc.wait(timeout=6)
        except subprocess.TimeoutExpired:proc.terminate();proc.wait(timeout=5)
if __name__=='__main__':
    args=sys.argv[1:] or ['health']
    ok=True
    for p in args:
        if p not in ('deepseek','openai','health'):raise SystemExit('Use health, deepseek or openai')
        ok=check(p) and ok
    raise SystemExit(0 if ok else 1)
