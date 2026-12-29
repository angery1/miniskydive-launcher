"""Run the official Windows companion with an isolated, short-lived local backend."""
import sys, os, contextlib, tempfile, ctypes, socket, time, threading, secrets, asyncio, json
from pathlib import Path
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from mini_core import ROOT, CORE, DEFAULT, MODELS, PROVIDERS, config, make_llm, ready, InUse, mouse_lock, note, diagnosis
sys.path.insert(0,str(CORE/'windows'))
os.chdir(ROOT/'runtime')

def message(text):
    ctypes.windll.user32.MessageBoxW(0,text,'MiniSkydive',0x40|0x10000)

class LocalSession:
    """No fixed and unauthenticated port. Only the companion receives the session URL."""
    def __init__(self,app,route):
        self.app=app
        self.route=route
    async def __call__(self,scope,receive,send):
        if scope['type'] not in ('http','websocket'):
            return await self.app(scope,receive,send)
        path=scope.get('path','')
        if not path.startswith(self.route+'/') or scope.get('client',('not-local',))[0]!='127.0.0.1':
            if scope['type']=='websocket':return await send({'type':'websocket.close','code':1008})
            await send({'type':'http.response.start','status':404,'headers':[]})
            return await send({'type':'http.response.body','body':b''})
        inner=path[len(self.route):]
        scope=dict(scope,path=inner,raw_path=inner.encode())
        return await self.app(scope,receive,send)

def run(provider,smoke=False):
    from skydive_agent.api.server import create_app
    from skydive_agent.agent.runtime import SkyDiveRuntime
    from skydive_agent.audio.asr import LocalSenseVoiceASR
    import miniskydive_win as win
    import uvicorn
    class OptionalVoice(LocalSenseVoiceASR):
        # Avoid downloading or loading a large model while the mic is paused.
        async def prewarm(self):
            return None
    class Companion(win.MiniSkydiveWindowsClient):
        def _toggle_mic(self):
            if not self.live_on and not all((ROOT/'models/sensevoice'/p).is_file()
                                            for p in ('tokens.txt','model.int8.onnx')):
                message('本地语音模型尚未安装。请先退出悬浮窗并运行 InstallVoice.cmd。仍可直接输入文字。\n'
                        'Quit the bar and run InstallVoice.cmd to enable voice. Text input is available.')
                return
            super()._toggle_mic()
    if not ready(provider): raise RuntimeError('missing_key')
    with mouse_lock(),tempfile.TemporaryDirectory(prefix='companion-',dir=ROOT/'state') as folder,socket.socket(socket.AF_INET,socket.SOCK_STREAM) as sock:
        sock.bind(('127.0.0.1',0))
        port=sock.getsockname()[1]
        route='/'+secrets.token_urlsafe(23)
        cfg=config(provider,folder,desktop=True)
        cfg.server.port=port
        llm=make_llm(cfg,provider)
        voice=OptionalVoice(cfg.asr,auto_download=False)
        runtime=SkyDiveRuntime(cfg,llm=llm,asr=voice)
        app=create_app(cfg,runtime=runtime)
        server=uvicorn.Server(uvicorn.Config(LocalSession(app,route),host='127.0.0.1',port=port,
                    access_log=False,log_level='error',log_config=None,timeout_graceful_shutdown=3))
        async def serve_background():
            try: await server.serve(sockets=[sock])
            finally:
                await voice.aclose()
                await llm.aclose()
        t=threading.Thread(target=lambda:asyncio.run(serve_background()),daemon=True)
        t.start()
        try:
            until=time.monotonic()+15
            while not server.started and t.is_alive() and time.monotonic()<until: time.sleep(.04)
            if not server.started: raise RuntimeError('backend_start_failed')
            win._win_settings_path=lambda: ROOT/'config'/('window-'+provider+'.json')
            keep=win._save_win_settings
            # Ignore transient credential boxes. All API keys come from Windows DPAPI.
            def save_prefs(data):
                allowed={'virtual_cursor','display_target','ui_language','theme','route_replies_to_captions',
                         'tts_enabled','capture_max_edge','jpeg_quality','max_edge','watch_max_edge','capture_jpeg_quality'}
                keep({k:v for k,v in data.items() if k in allowed})
            win._save_win_settings=save_prefs
            results={'profile':provider,'model':MODELS[provider]}
            if smoke:
                import httpx
                with httpx.Client(trust_env=False,timeout=6) as c:
                    base=f'http://127.0.0.1:{port}'
                    results['protected']=c.get(base+'/health').status_code==404
                    info=c.get(base+route+'/v1/config').json()
                    results['correct_profile']=info.get('model')==MODELS[provider] and info.get('has_token') and info.get('url')==cfg.llm.base_url
                def no_capture(*a,**kw): raise RuntimeError('No recording during UI check')
                win.capture_windows_screen=no_capture
            ui=Companion(f'ws://127.0.0.1:{port}{route}/v1/session',
                         max_edge=cfg.agent.watch_max_edge,owns_backend=False)
            ui._apply_live_state(False,status_hint='Paused')
            ui.root.title('MiniSkydive · '+MODELS[provider])
            if smoke:
                ui.root.withdraw()
                def end_test():
                    results.update(connected=bool(ui.session_id or app.state.sessions.active_count()),mic_paused=not ui.live_on,
                                   no_model_calls=not bool(llm.http_codes),ui_loaded=True,rich_ui=bool(ui._rich_ui))
                    ui._quit_app()
                ui.root.after(3200,end_test)
            ui.run()
            return results
        finally:
            server.should_exit=True
            t.join(timeout=7)
            if t.is_alive():server.force_exit=True;t.join(timeout=2)
if __name__=='__main__':
    chosen=sys.argv[1] if len(sys.argv)>1 else DEFAULT
    smoke='--smoke' in sys.argv
    if chosen not in PROVIDERS: raise SystemExit(2)
    try:
        with open(os.devnull,'w',encoding='utf-8') as quiet,contextlib.redirect_stdout(quiet),contextlib.redirect_stderr(quiet):
            report=run(chosen,smoke)
        if smoke:
            print(json.dumps(report))
            if not all(report[k] for k in ('protected','correct_profile','connected','mic_paused','no_model_calls','ui_loaded')): raise SystemExit(1)
    except InUse:
        if smoke: raise
        message('另一个 MiniSkydive 任务或悬浮窗正在使用桌面。请先等任务结束或退出原来的悬浮窗。')
    except Exception as exc:
        if smoke: raise
        note({'kind':'desktop_launch','status':'error','provider':chosen,'reason':diagnosis(exc)})
        message('未能启动 MiniSkydive。请检查启动器中的 API 设置和本地依赖。错误类型：'+type(exc).__name__)
