"""Drive the staged game's own UI event queue, without Windows input injection."""
import json,os,pathlib,re,struct,time

EXERCISES=['ai-game','lobby','mods','editor']
REQUIRED_MILESTONES={'ai-game':{'main-menu','single-player','random-map-setup','ai-lobby','gameplay','ai-game-final'},
                    'lobby':{'main-menu','lobby-open','lobby-later','lobby-other-multiplayer'}}


def add_session_arguments(ap):
    """Options of --exercise ai-game (round 39, TEST ONLY): a random-map game of N computer players plus the idle local
    human (offline observer mode is refused by the lobby and would end the game at once; see ai_game.py)."""
    g=ap.add_argument_group('ai-game exercise (round 39)')
    g.add_argument('--ai-players',type=int,default=4,help='computer players in lobby slots 1..N (1..7; default 4)')
    g.add_argument('--map-type',help='random-map type: a lobby combo line (case-insensitive name) or #index')
    g.add_argument('--map-size',help='map size: a lobby combo line (e.g. Tiny, Small) or #index')
    g.add_argument('--difficulty',help='difficulty: a lobby combo line or #index')
    g.add_argument('--lobby',action='append',default=[],metavar='CONTROL=VALUE',
                   help='any other lobby combo (control index on form 26) set to a line name or #index, e.g. 209=#2')
    g.add_argument('--lobby-check',action='append',default=[],metavar='CONTROL=0|1',
                   help='TEST ONLY: a lobby check box (form 26) set through the bridge check op (UICheckBox::SetChecked, the box '
                        'fires its own event), e.g. 217=0 (lock teams off), 218=0 (lock speed off)')
    g.add_argument('--no-civ-preempt',action='store_true',
                   help='do not open+cancel the civilization builder at game start (then the civ-timer inputs at '
                        '240/270/300 game s land on wall-time-dependent PTs and change the computers\' mBB49)')
    g.add_argument('--continue-after-engine-end',action='store_true',
                   help="evidence only: after the game's own end (single player: the idle human's defeat) choose options -> "
                        "Return to Game; the clock runs on but nothing is simulated (see ai_game.py)")
    g.add_argument('--no-human-defeat',action='store_true',
                   help='TEST ONLY (owner-approved 2026-11-01): the harness debugger keeps the idle human from being marked '
                        'out/defeated (EEWorld::Fn1391F2 / EEPlayer::Fn16AF5C entries, logged, image unpatched; '
                        'tools/boot/no_human_defeat.py), so the computers fight to a finish; the run ends when <= 1 '
                        'computer has victory units (or at the game\'s own end)')
    g.add_argument('--quit-to-summary',action='store_true',
                   help='TEST ONLY: after the game, leave it as a player does: options -> Exit -> Yes, the post game '
                        'summary (milestone post-game-summary), its Exit, the menu beneath it (milestone summary-exit)')
    g.add_argument('--max-game-seconds',type=float,default=0,
                   help='stop the ai-game exercise at this game time (0: run to the game end; the session --timeout still applies)')
    import save_load   # --save-at-pt / --load-save (TEST ONLY, round 39 saveload; tools/boot/save_load.py)
    save_load.add_arguments(g)
    import scenario_game   # --campaign (TEST ONLY, final validation lane scen; tools/boot/scenario_game.py)
    scenario_game.add_arguments(g)
    # TEST ONLY (round 39, agent input): the scripted human (tools/boot/human/human.py)
    g.add_argument('--human-script',type=pathlib.Path,
                   help='TEST ONLY: a scripted human player (tools/boot/human/human.py: "PT OP ARGS" lines); each input is '
                        'given through the game input path and pinned to the CT that starts at that server PT')
    g.add_argument('--stop-after-script',type=int,default=None,metavar='GAME_S',
                   help='with --human-script: end the play loop GAME_S game seconds after the driver logged "script complete" '
                        '(outcome script-complete; the per-PT streams cover the script and that tail)')
    g.add_argument('--human-settle-ms',type=int,default=150,help='with --human-script: real ms the UI gets after physics caught up, before each input')
    g.add_argument('--input-check',action='store_true',
                   help='tour/random-game with --play-seconds: after the play capture, press F3 twice through window '
                        'messages (WM_KEYDOWN/UP posted to the game window) and require the game to pause and resume: '
                        'the key travels the window layer, the Input System and the main form\'s hot key')


def _prepare_session(ctx):
    """--no-human-defeat (ai-game only): locate and check the two guarded functions in the staged image (original
    rvas fixed, full link by map name) and hand them to the harness debugger."""
    a=ctx['args']
    if getattr(a,'load_save',None) or getattr(a,'save_at_pt',None) is not None:
        if a.exercise!='ai-game':raise SystemExit('--save-at-pt / --load-save require --exercise ai-game')
    if getattr(a,'load_save',None):
        # TEST ONLY (save_load.py): the saved game goes into the stage's own Data/Saved Games (never the install)
        import save_load
        staged=save_load.stage_save(ctx['stage'],a.load_save,a.save_name)
        REQUIRED_MILESTONES['ai-game']={'main-menu','single-player','load-screen','ai-game-final'}
        print(f'TEST load-save: staged {a.load_save} as {staged}',flush=True)
    if getattr(a,'save_pinned',False):
        import save_load
        if a.save_at_pt is None or getattr(a,'human_script',None):raise SystemExit('--save-pinned needs --save-at-pt and no --human-script')
        # the game's own pinned save (EETestFixture.cpp, EE_TEST_SAVE_AT_PT): this harness runs x86_64 images, which the
        # scripted human's 32-bit driver cannot enter; the game queues the save itself at the pinned PT (use --lockstep)
        save_load.pin_in_game(a.save_at_pt,a.save_name)
        print(f'TEST save-pinned: the game saves at PT {a.save_at_pt} (EE_TEST_SAVE_AT_PT) as {a.save_name}',flush=True)
    if getattr(a,'campaign',None) or getattr(a,'scenario_file',None):
        if a.exercise!='ai-game' or getattr(a,'load_save',None):raise SystemExit('--campaign/--scenario-file require --exercise ai-game and no --load-save')
        if a.campaign and a.scenario_file:raise SystemExit('--campaign and --scenario-file are exclusive')
        if a.scenario_file:
            import scenario_game
            staged=scenario_game.stage_scenario(ctx['stage'],a.scenario_file)
            print(f'TEST scenario-file: staged {a.scenario_file} as {staged}',flush=True)
            REQUIRED_MILESTONES['ai-game']={'main-menu','single-player','random-map-setup','scenario-lobby','ai-game-final'}
        else:REQUIRED_MILESTONES['ai-game']={'main-menu','single-player','campaign-select','scenario-intro','ai-game-final'}
        # scenario loading writes archive members to GetTempPath (FSMemoryFile::FOpen): keep it inside the stage
        import os
        os.environ['TMP']=os.environ['TEMP']=str(pathlib.Path(ctx['stage']).resolve())
        print(f'TEST campaign: TMP/TEMP of the game process = {os.environ["TMP"]}',flush=True)
    if a.exercise=='lobby':
        # the lobby resolves the WON directory servers (WONLobby.cfg DirServer, gone): gethostbyname's autodial helper
        # open is refused, so the lookup fails as offline (exe_boot.c --refuse-autodial)
        return dict(harness_extra=('--refuse-autodial',))
    if not getattr(a,'no_human_defeat',False):return None
    if a.exercise!='ai-game':raise SystemExit('--no-human-defeat requires --exercise ai-game')
    import no_human_defeat
    (out,result,world),extra=no_human_defeat.harness_args(ctx['stage'],ctx.get('map'))
    rec=no_human_defeat.record(out,result,world);ctx['no_human_defeat']=rec
    print(f'TEST no-human-defeat: {no_human_defeat.OUT_SYMBOL} rva {out:#x}, {no_human_defeat.RESULT_SYMBOL} rva {result:#x}, '
          f'gWorld {world:#x} (local player only; image unpatched)',flush=True)
    return dict(harness_extra=extra,interventions=[rec])


def _finish_session(ctx,lines):
    rec=ctx.get('no_human_defeat')
    if rec is None:return None
    import no_human_defeat
    no_human_defeat.finish(rec,lines)   # the same dict is in the session json's test_interventions
    print(f'TEST no-human-defeat: {rec["hits"]} hits, {rec["skips"]} skipped'+(f'; {rec["stops"]}' if rec['stops'] else ''),flush=True)
    return dict(no_human_defeat=dict(hits=rec['hits'],skips=rec['skips']))


# Rendering gate (tour/random-game): a capture only proves that some frame was presented, and the UI draws through
# the same device as the 3D view, so a black game view passed for a long time (x64: a NaN light fade). Regions are
# fractions of the frame, laid out on the 800x600 game screen: the game view between the top bar and the bottom
# panel, left of the mini map frame; the mini map's inside. Calibrated on correct x64/i686 frames (view: 78% lit,
# ~3,000 colours; mini map at the start: 0.8-1.3% terrain pixels, grass and snow maps) and on the black x64 frames
# (view: 0.1% lit, 181 colours: the cursor; their mini map was right).
GAME_WINDOW_CLASSES=('Empire Earth Expansion','SSSI Empire Earth')   # Art of Conquest's window class, Empire Earth's
VIEW_REGION=(0.0,0.06,0.80,0.88)        # x0, y0, x1, y1
MINIMAP_REGION=(0.85,0.74,0.995,0.935)
VIEW_MIN_LIT=0.30                       # share of pixels with a channel above 24
VIEW_MIN_COLOURS=512                    # distinct colours at 5 bits per channel (not one uniform fill)
MINIMAP_MIN_TERRAIN=0.002               # share of lit pixels that are not the white view outline or a blue/red unit dot


def game_window(pid):
    """The game's main window (its class: GAME_WINDOW_CLASSES; visible, the largest) of process pid -> HWND or None"""
    import ctypes,ctypes.wintypes as w
    user=ctypes.windll.user32
    found=[]
    @ctypes.WINFUNCTYPE(w.BOOL,w.HWND,w.LPARAM)
    def visit(hwnd,_):
        owner=w.DWORD();user.GetWindowThreadProcessId(hwnd,ctypes.byref(owner))
        name=ctypes.create_unicode_buffer(64);user.GetClassNameW(hwnd,name,64)
        if owner.value==pid and name.value in GAME_WINDOW_CLASSES and user.IsWindowVisible(hwnd):
            r=w.RECT();user.GetClientRect(hwnd,ctypes.byref(r));found.append(((r.right-r.left)*(r.bottom-r.top),hwnd))
        return True
    user.EnumWindows(visit,0)
    return max(found)[1] if found else None


def press_key(hwnd,vk,scan):
    """A key press and release posted to the window (the window layer reads WM_KEYDOWN/UP as a keyboard would)"""
    import ctypes
    user=ctypes.windll.user32
    user.PostMessageW(hwnd,0x100,vk,1|(scan<<16))
    time.sleep(.3)
    user.PostMessageW(hwnd,0x101,vk,1|(scan<<16)|0xC0000000)


def click_lobby(hwnd,x,y,width=1024,height=768):
    """A left click at (x, y) of the WON lobby's layout (width x height, shown letterboxed in the client area:
    RTSGraphics::RenderLobby, PlatWindowManager::ScaleToSurface), posted as the mouse messages a click makes"""
    import ctypes,ctypes.wintypes as w
    user=ctypes.windll.user32
    r=w.RECT();user.GetClientRect(hwnd,ctypes.byref(r))
    cw,ch=r.right-r.left,r.bottom-r.top
    scale=min(cw/width,ch/height)
    cx=int((cw-width*scale)/2+x*scale);cy=int((ch-height*scale)/2+y*scale)
    lp=(cy<<16)|(cx&0xffff)
    user.PostMessageW(hwnd,0x200,0,lp)          # WM_MOUSEMOVE
    time.sleep(.2)
    user.PostMessageW(hwnd,0x201,1,lp)          # WM_LBUTTONDOWN (MK_LBUTTON)
    time.sleep(.15)
    user.PostMessageW(hwnd,0x202,0,lp)          # WM_LBUTTONUP


def left_button(hwnd,message):
    """A left button message posted at one fixed point of the window (the client area's corner): the game takes the
    mouse's motion, not its place, so the bridge's "mouse" puts the pointer and the button goes down and up where it is.
    message: 0x200 WM_MOUSEMOVE (once first: the point the others keep, so they make no motion), 0x201 down, 0x202 up"""
    import ctypes
    ctypes.windll.user32.PostMessageW(hwnd,message,1 if message==0x201 else 0,(8<<16)|8)


def input_check(pid,addresses,dismiss=None):
    """F3 (the main game form's pause hot key) twice: paused, then running again -> evidence dict; raises on failure.
    The game must be running first (a civilization form the timer opened is cancelled by dismiss)."""
    from game_state_probe import sample
    hwnd=game_window(pid)
    if not hwnd:raise RuntimeError('input check: no visible game window')
    end=time.monotonic()+30
    while sample(pid,addresses)['paused'] and time.monotonic()<end:
        if dismiss:dismiss()
        time.sleep(1)
    states=[sample(pid,addresses)['paused']]
    for _ in range(2):
        press_key(hwnd,0x72,0x3d)   # VK_F3, scan code DIK_F3
        end=time.monotonic()+15
        while time.monotonic()<end:
            time.sleep(.5)
            now=sample(pid,addresses)['paused']
            if now!=states[-1]:break
        states.append(now)
    ok=states==[False,True,False]
    print(f'INPUT CHECK F3 paused {states[0]} -> {states[1]} -> {states[2]}: {"ok" if ok else "FAILED"}',flush=True)
    if not ok:raise RuntimeError(f'input check failed: paused states {states}')
    return dict(key='F3',paused=states,ok=ok)


def frame_regions(pixels):
    """Measures the game view and the mini map of a 24/32-bit BMP (bytes): lit share, colours, terrain share."""
    off=struct.unpack_from('<I',pixels,10)[0];w,h=struct.unpack_from('<ii',pixels,18);bpp=struct.unpack_from('<H',pixels,28)[0]
    if bpp not in (24,32):raise RuntimeError(f'Rendering check: unsupported {bpp}-bit frame')
    b=bpp//8;stride=(w*b+3)&~3;H=abs(h)
    def measure(region):
        x0,y0,x1,y1=int(region[0]*w),int(region[1]*H),int(region[2]*w),int(region[3]*H)
        n=lit=terrain=0;colours=set()
        for y in range(y0,y1):
            row=off+((H-1-y) if h>0 else y)*stride
            for x in range(x0,x1):
                blue,green,red=pixels[row+x*b:row+x*b+3];n+=1
                top=max(red,green,blue)
                if top>24:lit+=1
                colours.add((red>>3,green>>3,blue>>3))
                if top>24 and min(red,green,blue)<235 and blue<=2*max(red,green) and red<=2*max(green,blue):terrain+=1
        return dict(pixels=n,lit=lit/n,colours=len(colours),terrain=terrain/n)
    return dict(width=w,height=H,view=measure(VIEW_REGION),minimap=measure(MINIMAP_REGION))


def check_rendering(pixels,label,minimap):
    """Fails the session when the game view is black or uniform (and, after play, when the mini map shows no terrain)."""
    found=frame_regions(pixels);view=found['view'];problems=[]
    if view['lit']<VIEW_MIN_LIT or view['colours']<VIEW_MIN_COLOURS:
        problems.append(f"game view black or uniform: {view['lit']:.1%} lit (need {VIEW_MIN_LIT:.0%}), "
                        f"{view['colours']} colours (need {VIEW_MIN_COLOURS})")
    if minimap and found['minimap']['terrain']<MINIMAP_MIN_TERRAIN:
        problems.append(f"mini map shows no terrain: {found['minimap']['terrain']:.2%} terrain pixels (need {MINIMAP_MIN_TERRAIN:.1%})")
    print(f"RENDER CHECK {label}: view {view['lit']:.1%} lit, {view['colours']} colours; mini map "
          f"{found['minimap']['terrain']:.2%} terrain{'' if minimap else ' (not checked)'}: {'FAIL' if problems else 'ok'}",flush=True)
    found.update(label=label,minimap_checked=minimap,problems=problems)
    if problems:raise RuntimeError(f'Rendering check failed on {label}: '+'; '.join(problems))
    return found


def exercise(stage,evidence,mode,addresses=None,play_seconds=0,options=None):
    stage,evidence=pathlib.Path(stage),pathlib.Path(evidence)
    evidence.mkdir(parents=True,exist_ok=True)
    results=[];seq=0
    def state():
        try:
            text=(stage/'ui-state.txt').read_text()
            lines=text.splitlines()
            return int(lines[0].split()[1]),int(lines[1].split()[1]),text
        except (OSError,ValueError,IndexError):return None
    def wait(form=None,ack=0,timeout=120):
        end=time.monotonic()+timeout*float(os.environ.get('EE_HARNESS_WAIT_SCALE','1'))   # (a checker build is slow)
        while time.monotonic()<end:
            found=state()
            if found and (form is None or found[0]==form) and found[1]>=ack:return found
            time.sleep(.25)
        raise RuntimeError(f'UI milestone timed out: form={form}, command={ack}; last={state()}')
    def capture(label,expected):
        found=wait(expected,seq)
        # The command is enqueued, then processed by the original UI thread.
        # Wait for a subsequent actual presented frame before recording pixels.
        stamp=(stage/'render.bmp').stat().st_mtime_ns
        end=time.monotonic()+15
        while time.monotonic()<end and (stage/'render.bmp').stat().st_mtime_ns<=stamp:time.sleep(.25)
        if (stage/'render.bmp').stat().st_mtime_ns<=stamp:raise RuntimeError('No subsequent framebuffer presented')
        time.sleep(.5)
        end=time.monotonic()+15
        while True:
            pixels=(stage/'render.bmp').read_bytes()
            if len(pixels)>=54 and pixels[:2]==b'BM' and struct.unpack_from('<I',pixels,2)[0]==len(pixels):break
            if time.monotonic()>end:raise RuntimeError('Incomplete framebuffer capture')
            time.sleep(.25)
        if len(set(pixels[54:]))<16:raise RuntimeError('Framebuffer capture is blank')
        (evidence/(label+'.bmp')).write_bytes(pixels)
        (evidence/(label+'.txt')).write_text(found[2],encoding='utf-8')
        results.append(dict(milestone=label,form=found[0],command=seq))
        (evidence/'milestones.json').write_text(json.dumps(results,indent=2)+'\n',encoding='utf-8')
        print(f'UI MILESTONE {label}: form {found[0]}',flush=True)
        return pixels
    def trigger(control,expected,label):
        nonlocal seq
        seq+=1;(stage/'test.command').write_text(f'{seq} {control}\n',encoding='ascii')
        capture(label,expected)
    capture('main-menu',12)
    if mode=='ai-game':
        from ai_game import run_ai_game
        def command(text):
            nonlocal seq
            seq+=1;(stage/'test.command').write_text(f'{seq} {text}\n',encoding='ascii')
            return seq
        trigger(0,6,'single-player')
        if not getattr(options,'load_save',None) and not getattr(options,'campaign',None):
            trigger(1,26,'random-map-setup')   # --load-save: ai_game loads; --campaign: scenario_game starts
        try:
            run_ai_game(stage,evidence,addresses,options,dict(state=state,wait=wait,capture=capture,command=command,
                                                             seq=lambda:seq),results,play_seconds)
        finally:
            (stage/'stop.request').write_text('exercise complete\n',encoding='ascii')
        return results
    if mode=='lobby':
        # TEST ONLY: main menu -> MultiPlayer (form 12 control 1: EEUIEMSEMultiPlayer -> EEStartExternalLobby); the WON
        # lobby draws through RTSGraphics::RenderLobby (WONGUI's platform backend), so its frames are presented frames
        try:
            seq+=1;(stage/'test.command').write_text(f'{seq} 1\n',encoding='ascii')
            print('UI ACTION MultiPlayer queued',flush=True)
            # the lobby runs its own event loop on the UI thread, so the fixture does not acknowledge the click
            # while it is open: wait for frames presented after it instead
            clicked=time.time_ns()
            def lobby_frame(label,after):
                end=time.monotonic()+60
                while time.monotonic()<end:
                    if (stage/'render.bmp').stat().st_mtime_ns>after:break
                    time.sleep(.25)
                else:raise RuntimeError(f'{label}: no frame presented after the click')
                time.sleep(.5)
                pixels=(stage/'render.bmp').read_bytes()
                if len(set(pixels[54:]))<16:raise RuntimeError(f'{label}: the frame is blank')
                (evidence/(label+'.bmp')).write_bytes(pixels)
                results.append(dict(milestone=label,form=None,command=seq))
                (evidence/'milestones.json').write_text(json.dumps(results,indent=2)+'\n',encoding='utf-8')
                print(f'UI MILESTONE {label}',flush=True)
            time.sleep(8)   # the lobby's first screen: init, resources, the first composite
            lobby_frame('lobby-open',clicked)
            time.sleep(5)
            lobby_frame('lobby-later',time.time_ns()-1)
            # Other Multiplayer (the LAN / Direct Connect screen): a click at its place in the lobby's 1024x768 layout
            pid=int(re.search(r'^pid (\d+)',state()[2],re.M).group(1))
            hwnd=game_window(pid)
            if hwnd is None:raise RuntimeError('the game window was not found')
            click_lobby(hwnd,621,643)
            print('UI ACTION lobby Other Multiplayer clicked',flush=True)
            time.sleep(4)
            lobby_frame('lobby-other-multiplayer',time.time_ns()-1)
            # EE_LOBBY_STEPS: more clicks at places of the lobby's layout, "x:y" comma separated, each captured after
            # (lobby-step-1, ...): to reach a screen of the lobby, such as a LAN game's room, and open its lists
            for n,step in enumerate(filter(None,os.environ.get('EE_LOBBY_STEPS','').split(',')),1):
                x,y=(int(v) for v in step.split(':'))
                click_lobby(hwnd,x,y)
                print(f'UI ACTION lobby click {x},{y}',flush=True)
                time.sleep(3)
                lobby_frame(f'lobby-step-{n}',time.time_ns()-1)
        finally:
            (stage/'stop.request').write_text('exercise complete\n',encoding='ascii')
        return results
    if mode=='editor':
        # TEST ONLY: main menu -> Game Tools (form 12 control 2) -> Scenario Editor (the tools form's first control with
        # an event), then a capture of the editor's form (1000) and of each tab named in EE_EDITOR_TABS (control
        # indexes of form 1000, comma separated). Each step prints the form reached, so a wrong index shows.
        def click(form,control,label,expected=None):
            nonlocal seq
            seq+=1;(stage/'test.command').write_text(f'{seq} click {form} {control}\n',encoding='ascii')
            wait(expected,seq);time.sleep(2)
            found=state();print(f'UI STEP {label}: form {found[0]}',flush=True)
            return capture(label,found[0])
        try:
            tools=int(os.environ.get('EE_EDITOR_TOOLS_CONTROL','2'))
            click(12,tools,'game-tools')
            form=state()[0]
            events=[int(m) for m in re.findall(r'^control (\d+) event-rva',state()[2],re.M)]
            print(f'UI NOTE form {form} controls with events: {events}',flush=True)
            pick=int(os.environ.get('EE_EDITOR_CONTROL',str(events[1] if len(events)>1 else 0)))
            click(form,pick,'editor-opening')
            wait(4294967295,seq,timeout=180);time.sleep(float(os.environ.get('EE_EDITOR_SETTLE','8')))
            capture('editor-main',4294967295)
            events=[int(m) for m in re.findall(r'^control (\d+) event-rva',state()[2],re.M)]
            print(f'UI NOTE form 1000 controls with events: {events}',flush=True)
            # EE_EDITOR_CLICKS: real left clicks, "x:y" in the pixels of a window EE_EDITOR_WINDOW wide and high
            # ("1920x1080"), comma separated; a capture after each (the mouse's own path, which a fired event skips)
            size=[int(v) for v in os.environ.get('EE_EDITOR_WINDOW','1920x1080').split('x')]
            pid=int(re.search(r'^pid (\d+)',state()[2],re.M).group(1))
            for n,at in enumerate(c for c in os.environ.get('EE_EDITOR_CLICKS','').split(',') if c.strip()):
                x,y=[int(v) for v in at.split(':')]
                click_lobby(game_window(pid),x,y,size[0],size[1]);time.sleep(3)
                print(f'UI STEP editor-click-{n} at {x},{y}: form {state()[0]}',flush=True)
                capture(f'editor-click-{n:02d}-{x}-{y}',state()[0])
            # the tabs: the radio buttons with the ids 220..226 (EEUIFScenarioEditor::CreatePanels), each checked in turn
            radios=dict((int(i),int(c)) for c,i in re.findall(r'^radio (\d+) id (\d+)',state()[2],re.M))
            for n,ident in enumerate(int(t) for t in os.environ.get('EE_EDITOR_TAB_IDS','').split(',') if t.strip()):
                if ident in radios:click(4294967295,radios[ident],f'editor-click-{n:02d}-tab-{ident}',4294967295)
                else:print(f'UI NOTE no radio button with the id {ident}',flush=True)
            # EE_EDITOR_PAGES: the editor's tabs 0..6 (sEditorTabs), each selected by the bridge's edtab and captured
            for n,page in enumerate(int(t) for t in os.environ.get('EE_EDITOR_PAGES','').split(',') if t.strip()):
                seq+=1;(stage/'test.command').write_text(f'{seq} edtab {page}\n',encoding='ascii')
                wait(None,seq);time.sleep(4)
                capture(f'editor-click-{n:02d}-page-{page}',state()[0])
            for n,tab in enumerate(t for t in os.environ.get('EE_EDITOR_TABS','').split(',') if t.strip()):
                click(4294967295,int(tab),f'editor-tab-{n}-{tab.strip()}',4294967295)
        finally:
            (stage/'stop.request').write_text('exercise complete\n',encoding='ascii')
        return results
    if mode=='mods':
        # TEST ONLY: the Game Settings screen's Mods page (src/Empire Earth/Mods/EEModSettingsPage.h). The stage's data
        # tree must hold a Mods folder with at least two mods (EE_HARNESS_OPEN_DATA), the first switched on by the run
        # (--config-pin "[Mods]Test Mod=1"); the form indexes are the page's layout's (EEModSettingsPage.h), moved
        # where a mod's own controls of the screen take them: mods.log then says where the page's begin.
        def step(text,label):
            nonlocal seq
            seq+=1;(stage/'test.command').write_text(f'{seq} {text}\n',encoding='ascii')
            capture(label,5)
        log=stage/'Mods'/'mods.log'
        found=re.search(r'the Mods page: .* at the places (\d+) and up',log.read_text(encoding='latin-1')) if log.is_file() else None
        shift=int(found.group(1))-20 if found else 0     # (20: the layout's title, its first place but the tab's)
        if shift:print(f"UI NOTE the Mods page's controls are {shift} places up",flush=True)
        page=lambda place:place+shift
        trigger(3,5,'settings-video')
        step('click 5 4','mods-tab')
        # EE_MODS_STEPS: commands of the bridge of one's own instead of the walk below, "<command>=<label>" separated
        # by ';', a place written {N} moved as the page's ("click 5 {156}=fold-row-1"); a capture after each. A command
        # "@x:y" is a real click there and "@x:y>x:y" a drag, x and y fractions of the window (the mouse's own path)
        if os.environ.get('EE_MODS_STEPS'):
            pid=int(re.search(r'^pid (\d+)',state()[2],re.M).group(1))
            for item in (s for s in os.environ['EE_MODS_STEPS'].split(';') if s.strip()):
                command,label=item.rsplit('=',1)
                if command.strip().startswith('@'):
                    points=[tuple(float(v) for v in p.split(':')) for p in command.strip()[1:].split('>')]
                    hwnd=game_window(pid)
                    def place(x,y):
                        nonlocal seq
                        seq+=1;(stage/'test.command').write_text(f'{seq} mouse 5 {int(x*10000)} {int(y*10000)}\n',
                                                                 encoding='ascii')
                        wait(None,seq);time.sleep(.3)
                    left_button(hwnd,0x200);time.sleep(.5)
                    place(*points[0]);left_button(hwnd,0x201);time.sleep(.5)
                    for a,b in zip(points,points[1:]):          # (in steps, as a hand drags)
                        for n in range(1,5):place(a[0]+(b[0]-a[0])*n/4,a[1]+(b[1]-a[1])*n/4)
                    left_button(hwnd,0x202);time.sleep(2)
                    print(f'UI STEP {label.strip()}: the mouse {command.strip()}',flush=True)
                    capture(label.strip(),5)
                    continue
                step(re.sub(r'\{(\d+)\}',lambda m:str(page(int(m.group(1)))),command.strip()),label.strip())
            (stage/'stop.request').write_text('exercise complete\n',encoding='ascii')
            return results
        step(f'check 5 {page(118)} 0','mods-first-off')
        step(f'check 5 {page(119)} 1','mods-second-on')
        step(f'click 5 {page(111)}','mods-second-chosen')
        step(f'click 5 {page(134)}','mods-first-down')
        step(f'click 5 {page(127)}','mods-second-up')
        step(f'click 5 {page(110)}','mods-first-chosen')
        step(f'check 5 {page(118)} 1','mods-as-started-a')
        step(f'check 5 {page(119)} 0','mods-as-started-b')
        step(f'check 5 {page(171)} 1','mods-startup-on')     # a setting read while the data loads: OK reads Restart
        step('click 5 60','mods-reset-defaults')    # ... and back to its default: OK again
        step(f'check 5 {page(189)} 1','mods-live-on')        # a setting that applies at once: OK stays OK
        step('click 5 2','mods-audio-tab')
        step('click 5 4','mods-tab-again')
        trigger(18,12,'settings-ok')                # OK: the live setting reaches the running mod, no restart
        (stage/'stop.request').write_text('exercise complete\n',encoding='ascii')
        return results
    if mode in ('settings','tour'):
        trigger(3,5,'settings-video')
        trigger(2,5,'settings-audio')
        trigger(3,5,'settings-interface')
        trigger(19,12,'settings-closed')
    if mode in ('random-game','tour'):
        trigger(0,6,'single-player')
        trigger(1,26,'random-map-setup')
        time.sleep(5) # Allow local-server readiness and queued lobby updates to settle.
        seq+=1;(stage/'test.command').write_text(f'{seq} 10\n',encoding='ascii')
        print('UI ACTION Start Game queued',flush=True)
        gameplay=wait(11,seq,timeout=150)
        from game_state_probe import sample
        pid=int(next(line.split()[1] for line in gameplay[2].splitlines() if line.startswith('pid ')))
        before=sample(pid,addresses);end=time.monotonic()+60
        while time.monotonic()<end:
            time.sleep(3);after=sample(pid,addresses)
            if after['world_players']>=2 and after['world_map']!='0x0' and after['physics_ticks_processed']>before['physics_ticks_processed']:break
        else:raise RuntimeError('Loaded gameplay/physics-processing telemetry did not advance')
        (evidence/'simulation.json').write_text(json.dumps(dict(samples=[before,after],physics_advanced=True),indent=2)+'\n',encoding='utf-8')
        rendered=[check_rendering(capture('gameplay',11),'gameplay',False)]
        print('GAME LAUNCHED: world rendered; physics-processing counter advanced; physical input and unit orders not tested',flush=True)
        if play_seconds:   # opt-in: keep the unattended game running, sampling the read-only telemetry every 10 s
            # the civilization timer (240/270/300 game s) opens a civilization form over the game and pauses it; a
            # long play reaches it: cancel it as the AI game does (ai_game.DISMISS: no simulation input)
            from ai_game import DISMISS

            def dismiss():
                nonlocal seq
                found=state()
                if found and found[0] in DISMISS:
                    seq+=1;(stage/'test.command').write_text(f'{seq} {DISMISS[found[0]]}\n',encoding='ascii')
                    wait(11,seq,timeout=30)
                    print(f'PLAY civilization form {found[0]} cancelled',flush=True)
            samples=[after];end=time.monotonic()+play_seconds
            while time.monotonic()<end:
                time.sleep(10);dismiss();samples.append(sample(pid,addresses))
                print(f"PLAY t+{len(samples)*10-10}s physics_ticks={samples[-1]['physics_ticks_processed']} paused={samples[-1]['paused']}",flush=True)
            (evidence/'play.json').write_text(json.dumps(dict(seconds=play_seconds,samples=samples),indent=2)+'\n',encoding='utf-8')
            time.sleep(2);dismiss()   # the form may open between the last sample and the capture
            # the mini map shows the explored terrain around the start once the game has run (checked from 10 s of play)
            rendered.append(check_rendering(capture('play',11),'play',play_seconds>=10))
            if getattr(options,'input_check',False):
                (evidence/'input.json').write_text(json.dumps(input_check(pid,addresses,dismiss),indent=2)+'\n',encoding='utf-8')
        (evidence/'rendering.json').write_text(json.dumps(rendered,indent=2)+'\n',encoding='utf-8')
        (stage/'stop.request').write_text('exercise complete\n',encoding='ascii')
    else:
        (stage/'stop.request').write_text('exercise complete\n',encoding='ascii')
    return results


def prepare_session(ctx):
    """_prepare_session, plus --human-script (TEST ONLY, round 39 agent input; tools/boot/human/human.py)."""
    result=_prepare_session(ctx)
    a=ctx['args']
    if getattr(a,'human_script',None):
        if a.exercise!='ai-game':raise SystemExit('--human-script requires --exercise ai-game')
        import sys;sys.path.insert(0,str(pathlib.Path(__file__).resolve().parent/'human'))
        import human
        # a scenario / campaign / loaded game has no civilization-builder preempt (ai_game): the driver must not wait for it
        no_civ=bool(getattr(a,'campaign',None) or getattr(a,'scenario_file',None) or getattr(a,'load_save',None))
        rec=human.prepare(ctx,a.human_script,a.human_settle_ms,no_civ_wait=no_civ);ctx['human']=rec
        result=dict(result or {});result['interventions']=list(result.get('interventions',()))+[rec]
    return result


def finish_session(ctx,lines):
    result=_finish_session(ctx,lines)
    if ctx.get('human') is not None:
        import human
        result=dict(result or {});result['human']=human.finish(ctx,ctx['human'],lines)
    return result
