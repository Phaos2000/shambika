using System;
using System.Runtime.InteropServices;
using System.Threading;

public static class PackageGuiExtra
{
    [StructLayout(LayoutKind.Sequential)] struct Rect { public int left, top, right, bottom; }
    [StructLayout(LayoutKind.Sequential)] struct Point { public int x, y; }
    [DllImport("user32.dll")] static extern bool PostMessage(IntPtr hwnd, uint msg, IntPtr wParam, IntPtr lParam);
    [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr hwnd);
    [DllImport("user32.dll")] static extern IntPtr GetAncestor(IntPtr hwnd, uint flags);
    [DllImport("user32.dll")] static extern IntPtr SetFocus(IntPtr hwnd);
    [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr hwnd, out Rect rect);
    [DllImport("user32.dll")] static extern bool ClientToScreen(IntPtr hwnd, ref Point point);
    [DllImport("user32.dll")] static extern bool SetCursorPos(int x, int y);
    [DllImport("user32.dll")] static extern IntPtr WindowFromPoint(Point point);
    [DllImport("user32.dll")] static extern void mouse_event(uint flags, uint dx, uint dy, uint data, UIntPtr extra);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr hwnd, out uint pid);
    [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
    [DllImport("user32.dll")] static extern bool AttachThreadInput(uint from, uint to, bool attach);
    [DllImport("user32.dll")] static extern int GetSystemMetrics(int index);
    public static int ScreenWidth() { return GetSystemMetrics(0); }
    public static int ScreenHeight() { return GetSystemMetrics(1); }

    [StructLayout(LayoutKind.Sequential)]
    struct Input { public uint type; public InputUnion U; }
    [StructLayout(LayoutKind.Explicit, Size=32)]
    struct InputUnion { [FieldOffset(0)] public KeyboardInput ki; }
    [StructLayout(LayoutKind.Sequential)]
    struct KeyboardInput { public ushort wVk, wScan; public uint dwFlags, time; public IntPtr dwExtraInfo; }
    [DllImport("user32.dll", SetLastError=true)]
    static extern uint SendInput(uint nInputs, Input[] inputs, int size);
    const uint INPUT_KEYBOARD=1, KEYEVENTF_KEYUP=0x0002, KEYEVENTF_UNICODE=0x0004;

    static void Mouse(IntPtr target,double fx,double fy,bool right)
    {
        Rect rect;
        if(!GetClientRect(target,out rect)) throw new Exception("GetClientRect failed");
        int x=(int)Math.Round(fx*rect.right), y=(int)Math.Round(fy*rect.bottom);
        uint pid;
        uint thread=GetWindowThreadProcessId(target,out pid), here=GetCurrentThreadId();
        bool joined=thread!=here && AttachThreadInput(here,thread,true);
        try
        {
            SetForegroundWindow(GetAncestor(target,2));
            SetFocus(target);
            var p=new Point{x=x,y=y};
            if(!ClientToScreen(target,ref p)) throw new Exception("ClientToScreen failed");
            uint down=right?0x0008u:0x0002u, up=right?0x0010u:0x0004u;
            uint msgDown=right?0x0204u:0x0201u, msgUp=right?0x0205u:0x0202u;
            // Use actual system mouse input. WindowFromPoint may identify a modal
            // child over the editor; the cursor event must reach that topmost window.
            if(!SetCursorPos(p.x,p.y)) throw new Exception("SetCursorPos failed");
            mouse_event(down,0,0,0,UIntPtr.Zero);
            mouse_event(up,0,0,0,UIntPtr.Zero);
        }
        finally { if(joined) AttachThreadInput(here,thread,false); }
    }

    public static void Click(IntPtr target,double fx,double fy) { Mouse(target,fx,fy,false); }
    public static int InputSize() { return Marshal.SizeOf(typeof(Input)); }

    static void SendShift(bool down)
    {
        var input=new Input { type=INPUT_KEYBOARD, U=new InputUnion { ki=new KeyboardInput { wVk=0x10, wScan=0, dwFlags=down?0u:KEYEVENTF_KEYUP } } };
        if(SendInput(1,new[]{input},Marshal.SizeOf(typeof(Input)))!=1)
            throw new Exception("SendInput SHIFT failed: "+Marshal.GetLastWin32Error());
    }
    public static void ShiftClick(IntPtr target,double fx,double fy)
    {
        SendShift(true);
        try { Mouse(target,fx,fy,false); }
        finally { SendShift(false); }
    }
    public static void PressKey(IntPtr target, ushort virtualKey)
    {
        uint pid;
        uint targetThread=GetWindowThreadProcessId(target,out pid), here=GetCurrentThreadId();
        bool joined=targetThread!=here && AttachThreadInput(here,targetThread,true);
        try
        {
            SetForegroundWindow(GetAncestor(target,2));
            SetFocus(target);
            var down=new Input { type=INPUT_KEYBOARD, U=new InputUnion { ki=new KeyboardInput { wVk=virtualKey, wScan=0, dwFlags=0 } } };
            var up=new Input { type=INPUT_KEYBOARD, U=new InputUnion { ki=new KeyboardInput { wVk=virtualKey, wScan=0, dwFlags=KEYEVENTF_KEYUP } } };
            if(SendInput(1,new[]{down},Marshal.SizeOf(typeof(Input)))!=1) throw new Exception("SendInput key down failed: "+Marshal.GetLastWin32Error());
            if(SendInput(1,new[]{up},Marshal.SizeOf(typeof(Input)))!=1) throw new Exception("SendInput key up failed: "+Marshal.GetLastWin32Error());
        }
        finally { if(joined) AttachThreadInput(here,targetThread,false); }
    }
    public static void PasteClipboard(IntPtr target)
    {
        uint pid;
        uint targetThread=GetWindowThreadProcessId(target,out pid), here=GetCurrentThreadId();
        bool joined=targetThread!=here && AttachThreadInput(here,targetThread,true);
        try
        {
            SetForegroundWindow(GetAncestor(target,2));
            SetFocus(target);
            var inputs=new Input[] {
                new Input { type=INPUT_KEYBOARD, U=new InputUnion { ki=new KeyboardInput { wVk=0x11, wScan=0, dwFlags=0 } } },
                new Input { type=INPUT_KEYBOARD, U=new InputUnion { ki=new KeyboardInput { wVk=0x56, wScan=0, dwFlags=0 } } },
                new Input { type=INPUT_KEYBOARD, U=new InputUnion { ki=new KeyboardInput { wVk=0x56, wScan=0, dwFlags=KEYEVENTF_KEYUP } } },
                new Input { type=INPUT_KEYBOARD, U=new InputUnion { ki=new KeyboardInput { wVk=0x11, wScan=0, dwFlags=KEYEVENTF_KEYUP } } }
            };
            if(SendInput((uint)inputs.Length,inputs,Marshal.SizeOf(typeof(Input)))!=inputs.Length)
                throw new Exception("SendInput Ctrl+V failed: "+Marshal.GetLastWin32Error());
        }
        finally { if(joined) AttachThreadInput(here,targetThread,false); }
    }

    public static void DoubleClick(IntPtr target,double fx,double fy)
    {
        Click(target,fx,fy);Thread.Sleep(85);Click(target,fx,fy);
    }
    public static void RightClick(IntPtr target,double fx,double fy) { Mouse(target,fx,fy,true); }

    public static void TypeText(IntPtr target, string text)
    {
        uint pid;
        uint targetThread=GetWindowThreadProcessId(target,out pid), here=GetCurrentThreadId();
        bool joined=targetThread!=here && AttachThreadInput(here,targetThread,true);
        try
        {
            SetForegroundWindow(GetAncestor(target,2));
            SetFocus(target);
            foreach(char ch in text)
            {
                var down=new Input { type=INPUT_KEYBOARD, U=new InputUnion { ki=new KeyboardInput { wVk=0, wScan=ch, dwFlags=KEYEVENTF_UNICODE } } };
                var up=new Input { type=INPUT_KEYBOARD, U=new InputUnion { ki=new KeyboardInput { wVk=0, wScan=ch, dwFlags=KEYEVENTF_UNICODE|KEYEVENTF_KEYUP } } };
                if(SendInput(1,new[]{down},Marshal.SizeOf(typeof(Input)))!=1) throw new Exception("SendInput Unicode down failed: "+Marshal.GetLastWin32Error());
                if(SendInput(1,new[]{up},Marshal.SizeOf(typeof(Input)))!=1) throw new Exception("SendInput Unicode up failed: "+Marshal.GetLastWin32Error());
                Thread.Sleep(18);
            }
        }
        finally { if(joined) AttachThreadInput(here,targetThread,false); }
    }
}
