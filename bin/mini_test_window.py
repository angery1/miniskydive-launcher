"""Only this disposable window may be observed or clicked during the integration check."""
import asyncio, ctypes as ct, io, os, secrets, time, tkinter as tk
from ctypes import wintypes as wt
from pathlib import Path
from PIL import Image, ImageTk, ImageGrab, ImageDraw, ImageFont
from skydive_agent.actions.windows_executor import WindowsExecutor,enable_windows_dpi_awareness
from skydive_agent.types import ActionResult,ScreenFrame
from mini_keys import ROOT
user32=ct.WinDLL('user32',use_last_error=True)
user32.WindowFromPoint.argtypes=[wt.POINT]
user32.WindowFromPoint.restype=wt.HWND
user32.GetAncestor.argtypes=(wt.HWND,wt.UINT)
user32.GetAncestor.restype=wt.HWND
def drawcard(label,side,done):
    im=Image.new('RGB',(840,456),'#f3f6f9')
    canvas=ImageDraw.Draw(im)
    fonts=Path(os.environ['WINDIR'])/'Fonts'
    def txt(x,y,s,size,color,bold=False,anchor='lm'):
        face='segoeuib.ttf' if bold else 'segoeui.ttf'
        canvas.text((x,y),s,fill=color,anchor=anchor,font=ImageFont.truetype(str(fonts/face),size))
    canvas.rounded_rectangle((0,0,839,455),radius=0,outline='#acb9c6',width=2)
    canvas.ellipse((42,35,56,49),fill='#008262' if done else '#1157db')
    txt(68,42,'MiniSkydive    /    Windows',21,'#34465a',True)
    txt(799,42,label,19,'#55677c',False,'rm')
    canvas.line((41,83,799,83),fill='#cad3dd',width=2)
    txt(420,143,'Click verified' if done else 'Desktop control test',37,'#102238',True,'mm')
    txt(420,196,'The target received one click.' if done else 'Test window only. No documents are open here.',22,'#516377',False,'mm')
    if not done:
        for i,l in enumerate((72,452)):
            target=side==i
            canvas.rounded_rectangle((l,251,l+316,353),radius=16,fill='#155cbc' if target else '#e0e7ef')
            txt(l+158,301,'VERIFY' if target else 'Cancel',26,'#ffffff' if target else '#4e6175',True,'mm')
    else:
        canvas.rounded_rectangle((192,251,648,353),radius=16,fill='#c7f3e2')
        txt(420,301,'SUCCESS',29,'#00684e',True,'mm')
    txt(420,414,'This test closes automatically.    Esc to stop.',17,'#647487',False,'mm')
    return im

class Demo:
    def __init__(self,provider,model):
        enable_windows_dpi_awareness()
        self.provider=provider
        self.side=secrets.randbelow(2)
        self.images=[drawcard(model,self.side,x) for x in (False,True)]
        self.hit=None
        self.attempt=None
        self.sent=False
        self.input_ok=False
        self.observed=[False,False]
        self.reporting=False
        self.click_tick=0
        self.running=False
        self.execution=WindowsExecutor(coord_space='pixel')
        self.shown=False
        self.before=wt.POINT()
        user32.GetCursorPos(ct.byref(self.before))
    def render(self):
        self.canvas.itemconfig(self.imgid,image=self.tkimages[int(bool(self.hit))])
        self.w.update_idletasks()
    def pressed(self,evt):
        if self.sent and not self.hit and self.attempt and abs(evt.x-self.attempt[0])<5 and abs(evt.y-self.attempt[1])<5:
            self.hit=[evt.x,evt.y]
            self.click_tick=time.monotonic()
            self.render()
    async def pump(self):
        while self.running:
            self.w.update()
            await asyncio.sleep(.014)
    async def start(self):
        self.w=w=tk.Tk()
        w.withdraw()
        w.title('MiniSkydive • Test')
        w.overrideredirect(True)
        w.attributes('-topmost',True)
        ww,wh=self.images[0].size
        if w.winfo_screenwidth()<ww or w.winfo_screenheight()<wh:
            w.destroy()
            raise RuntimeError('display_mismatch')
        w.geometry(f'{ww}x{wh}+{(w.winfo_screenwidth()-ww)//2}+{(w.winfo_screenheight()-wh)//2}')
        self.tkimages=[ImageTk.PhotoImage(im,master=w) for im in self.images]
        self.canvas=tk.Canvas(w,width=ww,height=wh,highlightthickness=0,bd=0)
        self.canvas.pack()
        self.imgid=self.canvas.create_image(0,0,anchor='nw',image=self.tkimages[0])
        self.canvas.bind('<ButtonRelease-1>',self.pressed)
        w.deiconify()
        w.lift()
        w.update()
        self.x,self.y=self.canvas.winfo_rootx(),self.canvas.winfo_rooty()
        self.handle=user32.GetAncestor(self.canvas.winfo_id(),2)
        self.bounds=(self.x,self.y,ww,wh)
        self.running=True
        self.task=asyncio.create_task(self.pump())
        await asyncio.sleep(.33)
        self.shown=True
    def contains(self,x,y):
        hwnd=user32.WindowFromPoint(wt.POINT(x+self.x,y+self.y))
        if not hwnd or user32.GetAncestor(hwnd,2)!=self.handle: return False
        pid=wt.DWORD()
        user32.GetWindowThreadProcessId(wt.HWND(hwnd),ct.byref(pid))
        return pid.value==os.getpid()
    def frame(self,seq):
        # Only expose a bitmap byte-for-byte identical to the test window we drew.
        if not self.running: raise ValueError('test window closed')
        idx=int(bool(self.hit))
        ref=self.images[idx]
        x,y,w,h=self.bounds
        image=ImageGrab.grab(bbox=(x,y,x+w,y+h),all_screens=True).convert('RGB')
        if image.tobytes()!=ref.tobytes():
            # A transient occluder must never become model input.
            if not self.observed[idx]:
                raise RuntimeError('display_mismatch')
            image=ref
        else:
            self.observed[idx]=True
        buf=io.BytesIO()
        image.save(buf,format='JPEG',quality=91)
        return ScreenFrame(jpeg_bytes=buf.getvalue(),width=w,height=h,seq=seq,display_bounds=self.bounds)
    async def execute(self,cmd,frame):
        if cmd.verb in ('noop','wait','done','say','escalate','clear'):
            return await self.execution.execute(cmd,frame)
        if cmd.verb!='click' or self.sent or cmd.args.get('button','left')!='left':
            return ActionResult(command=cmd,ok=False,error='Only one left click on VERIFY permitted.')
        x,y=round(cmd.args['x']),round(cmd.args['y'])
        left=[72,452][self.side]
        self.attempt=[x,y]
        if not (left+6<x<left+310 and 257<y<347 and frame and frame.display_bounds==self.bounds and self.contains(x,y)):
            return ActionResult(command=cmd,ok=False,error='Not the requested button. Stay in test window.')
        self.sent=True
        result=await self.execution.execute(cmd,frame)
        self.input_ok=result.ok and not result.simulated
        await asyncio.sleep(.12)
        return result
    async def proof(self):
        await asyncio.sleep(.09)
        try: await asyncio.to_thread(self.frame,100)
        except Exception: pass
        return {'verified_click':bool(self.input_ok and self.hit and all(self.observed)),
                'click_xy':self.hit,'screen_before':self.observed[0],'screen_after':self.observed[1],
                'target_half':'left' if self.side==0 else 'right','requested_xy':self.attempt}
    async def close(self):
        if not self.running: return
        if self.hit: await asyncio.sleep(max(0,.49-(time.monotonic()-self.click_tick)))
        self.running=False
        await asyncio.gather(self.task,return_exceptions=True)
        if self.hit:
            p=wt.POINT()
            user32.GetCursorPos(ct.byref(p))
            if abs(p.x-self.x-self.hit[0])<4 and abs(p.y-self.y-self.hit[1])<4: user32.SetCursorPos(self.before.x,self.before.y)
        self.w.destroy()
        self.tkimages=[]
