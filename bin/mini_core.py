"""Local MiniSkydive runtime profiles for interactive Windows and stdio."""
import os, sys, time, tomllib, json, contextlib, re
from pathlib import Path
from mini_keys import ROOT, get, ready as saved, official, valid_base

# A managed core is separate from the original checkout and its virtual environment.
CORE = ROOT/'core' if (ROOT/'core'/'revision.txt').is_file() else ROOT/'app'
sys.path.insert(0,str(CORE/'src'))
# Do not inherit configuration or provider credentials from the invoking CLI.
for n in list(os.environ):
    if n.upper().startswith(('SKYDIVE_','OPENAI_','DEEPSEEK_','ANTHROPIC_','GEMINI_')) or n.upper() in {'GOOGLE_API_KEY','CODEX_API_KEY','AZURE_OPENAI_API_KEY'}:
        os.environ.pop(n,None)
os.environ['PYTHONDONTWRITEBYTECODE']='1'
os.environ['TMP']=os.environ['TEMP']=str(ROOT/'runtime')
os.environ['SKYDIVE_LOCAL_ASR_DIR']=str(ROOT/'models'/'sensevoice')
for n in ('NO_PROXY','no_proxy'):
    os.environ[n]=','.join(filter(None,[os.environ.get(n,''),'127.0.0.1','localhost','::1']))
PROFILES = tomllib.loads((ROOT/'config'/'profiles.toml').read_text(encoding='utf-8-sig'))
PROVIDERS = ('deepseek','openai')
DEFAULT=PROFILES['default_provider']
BASES={k:PROFILES[k]['base_url'] for k in PROVIDERS}
if DEFAULT not in PROVIDERS or not all(valid_base(k,BASES[k]) for k in PROVIDERS):
    raise ValueError('Check the API settings in MiniSkydive.')
MODELS={k:PROFILES[k]['model'] for k in PROVIDERS}
if not all(re.fullmatch(r'[A-Za-z0-9][A-Za-z0-9._:+/-]{0,119}',m) and 'sk-' not in m.lower() for m in MODELS.values()):
    raise ValueError('Check the model names in MiniSkydive.')
def ready(provider):
    return saved(provider,BASES[provider])
def health():
    return dict(status='ready',platform='Windows',default_provider=DEFAULT,providers={
        k:dict(model=MODELS[k],official_endpoint=BASES[k] if official(k,BASES[k]) else None,
               endpoint_type='official' if official(k,BASES[k]) else 'custom',key_saved=ready(k)) for k in PROVIDERS
    }, mode='on-demand', shared_lock=True, emergency_stop='Esc',idle_screen_capture=False)
def note(event):
    # Never log screenshots, task text, user data, HTTP headers or API content.
    row={'time':time.strftime('%Y-%m-%dT%H:%M:%S%z')}
    row.update({k:v for k,v in event.items() if k in (
        'status','client','provider','model','seconds','steps','test_window',
        'verified_click','usage','http_status','reason','run_id','kind','transport')})
    try:
        with (ROOT/'logs'/'usage.jsonl').open('a',encoding='utf-8') as f: f.write(json.dumps(row,ensure_ascii=True)+'\n')
    except OSError: pass

class InUse(Exception): pass
@contextlib.contextmanager
def mouse_lock():
    import msvcrt
    with (ROOT/'runtime'/'desktop.lock').open('a+b') as f:
        if not f.tell(): f.write(b'0'); f.flush()
        f.seek(0)
        try: msvcrt.locking(f.fileno(),msvcrt.LK_NBLCK,1)
        except OSError as exc: raise InUse('desktop_busy') from exc
        try: yield
        finally:
            f.seek(0)
            msvcrt.locking(f.fileno(),msvcrt.LK_UNLCK,1)

def config(provider,runs,*,demo=False,desktop=False):
    from skydive_agent.config import AppConfig
    if provider not in PROVIDERS: raise ValueError('unknown_provider')
    cfg=AppConfig()
    cfg.server.host='127.0.0.1'
    cfg.server.port=8790
    cfg.llm.base_url=BASES[provider]
    cfg.llm.model=MODELS[provider]
    cfg.llm.api_key_env=''
    # Never export a credential to child processes or the desktop settings panel.
    cfg.llm.api_key_value='managed-by-windows-dpapi' if ready(provider) else ''
    cfg.llm.dialect=provider
    cfg.llm.timeout_s=45
    cfg.llm.action_max_tokens=512 if demo else 768
    cfg.llm.reflect_max_tokens=1200 if demo else 3072
    cfg.llm.action_temperature=None
    cfg.llm.reflect_temperature=None
    cfg.llm.reflect_reasoning_effort='low'
    cfg.context.runs_dir=str(runs)
    cfg.context.persistent_desktop_memory=False
    cfg.context.restore_recent_memory=False
    cfg.context.prefill_on_rollover=False
    cfg.context.frame_retention_max_files=45
    cfg.context.frame_retention_min_keep=4
    cfg.context.frame_retention_max_bytes=48*1024*1024
    cfg.asr.mode='local'
    cfg.asr.local_profile='sensevoice-small'
    cfg.asr.local_model_dir=str(ROOT/'models'/'sensevoice')
    cfg.vad.backend='silero'
    a=cfg.agent
    a.device_target='windows'
    a.coord_space='pixel'
    a.dry_run=False
    a.auto_capture_screen=not demo
    a.allow_slow_bash=False
    a.proactive_screen_watch=False
    a.early_action_on_partial=False
    a.max_steps_per_task=3 if demo else int(PROFILES['max_steps'])
    a.fast_burst_max_steps=min(8,a.max_steps_per_task)
    a.watch_max_edge=int(PROFILES['max_edge'])
    a.jpeg_quality=int(PROFILES['quality'])
    a.reflect_mode='always'
    a.post_action_settle_ms=240
    a.post_action_fresh_timeout_ms=540
    cfg.tts.enabled=False
    return cfg

def diagnosis(message):
    text=str(message)
    low=text.lower()
    # Only report a known error category rather than a provider-supplied body.
    codes=['insufficient_quota','invalid_api_key','insufficient_balance','insufficient balance',
           'billing_hard_limit_reached','rate_limit_exceeded','model_not_found','unsupported_parameter','unsupported_value',
           'invalid_request_error','access_terminated','permission_denied','organization must be verified',
           'not supported','not permitted','not have access','must be verified','invalid image',
           'timeout','timed out','connection','certificate_verify_failed','desktop_busy','empty response',
           'display_mismatch','screenshot','cancelled','stopped','max_steps']
    return next((code for code in codes if code in low),'execution_failed')
def make_llm(cfg,provider):
    import httpx
    from skydive_agent.llm.client import UnifiedDualModeLLM
    base=BASES[provider]
    class OfficialHTTP(httpx.AsyncClient):
        def build_request(self,method,url,**kw):
            if str(url)!=base+'/chat/completions' or method.upper()!='POST':
                raise RuntimeError('Disabled provider endpoint')
            data=dict(kw.get('json') or {})
            if data.get('model')!=MODELS[provider]:
                raise RuntimeError('model_not_found')
            if provider=='openai' and official(provider,base):
                # The upstream /chat/completions adapter still uses legacy max_tokens.
                data['max_completion_tokens']=data.pop('max_tokens',cfg.llm.action_max_tokens)
                data.pop('reasoning_effort',None)
                if MODELS[provider].startswith(('gpt-6.','gpt-5.')):
                    data['reasoning_effort']='none' if data.get('stream') else 'low'
                data['store']=False
                for key in ('thinking','temperature','chat_template_kwargs','top_p'): data.pop(key,None)
            kw['json']=data
            headers=dict(kw.get('headers') or {})
            headers.pop('X-SkyDive-Session-Id',None)
            credential=get(provider,base)
            if not credential:raise RuntimeError('missing_key')
            headers['Authorization']='Bearer '+credential
            kw['headers']=headers
            return super().build_request(method,url,**kw)
    class Official(UnifiedDualModeLLM):
        def __init__(self,http_client,session=None):
            super().__init__(cfg.llm,http_client=http_client,session_id=session)
            self._dedup_checked=True
            self._dedup_enabled=False
            self.usage={'requests':0,'prompt_tokens':0,'completion_tokens':0,'cached_tokens':0}
            self.http_codes=[]
            self.problem=None
        def for_session(self,session_id):
            return Official(self._client,session_id)
        async def detect_max_model_len(self):
            return None
        async def track(self,res):
            self.http_codes.append(res.status_code)
            if res.status_code>=400:
                await res.aread()
                self.problem=diagnosis(res.text[:1800])
        def count(self,u):
            u=u or {}
            self.usage['requests']+=1
            self.usage['prompt_tokens']+=int(u.get('prompt_tokens') or 0)
            self.usage['completion_tokens']+=int(u.get('completion_tokens') or 0)
            details=u.get('prompt_tokens_details') or u.get('input_tokens_details') or {}
            self.usage['cached_tokens']+=int(u.get('prompt_cache_hit_tokens') or details.get('cached_tokens') or 0)
            if 'cache_write_tokens' in details:
                self.usage['cache_write_tokens']=self.usage.get('cache_write_tokens',0)+int(details['cache_write_tokens'] or 0)
        async def stream_fast_action(self,messages):
            self.last_usage={}
            try:
                async for value in super().stream_fast_action(messages):
                    yield value
            finally: self.count(self.last_usage)
        async def reflect_low_thinking(self,messages):
            result=await super().reflect_low_thinking(messages)
            self.count(result.usage)
            return result
    client=OfficialHTTP(timeout=httpx.Timeout(cfg.llm.timeout_s,connect=10),follow_redirects=False)
    llm=Official(client)
    llm._owns_client=True
    client.event_hooks['response'].append(llm.track)
    return llm
