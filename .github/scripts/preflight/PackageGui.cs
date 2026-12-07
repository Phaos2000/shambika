using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
using System.Text;

public static class PackageGui {
    public delegate bool WindowVisitor(IntPtr window, IntPtr arg);
    [StructLayout(LayoutKind.Sequential)] public struct Rect { public int left, top, right, bottom; }
    [DllImport("user32")] static extern bool EnumWindows(WindowVisitor visitor, IntPtr arg);
    [DllImport("user32")] static extern bool EnumChildWindows(IntPtr parent, WindowVisitor visitor, IntPtr arg);
    [DllImport("user32")] static extern bool IsWindowVisible(IntPtr hwnd);
    [DllImport("user32", CharSet=CharSet.Unicode)] static extern int GetClassName(IntPtr hwnd, StringBuilder text, int count);
    [DllImport("user32")] static extern uint GetWindowThreadProcessId(IntPtr hwnd, out uint pid);
    [DllImport("user32")] static extern bool GetWindowRect(IntPtr hwnd, out Rect rect);
    [DllImport("user32")] static extern IntPtr GetAncestor(IntPtr hwnd, uint type);
    [DllImport("user32")] static extern bool SetForegroundWindow(IntPtr hwnd);
    [DllImport("user32")] static extern IntPtr SetFocus(IntPtr hwnd);
    [DllImport("user32")] static extern bool AttachThreadInput(uint from, uint to, bool attach);
    [DllImport("kernel32")] static extern uint GetCurrentThreadId();
    [DllImport("user32")] static extern bool PostMessage(IntPtr hwnd, uint message, IntPtr wp, IntPtr lp);
    [DllImport("user32")] static extern bool PrintWindow(IntPtr hwnd, IntPtr dc, uint flags);
    [DllImport("user32")] public static extern bool SetProcessDPIAware();

    public static IntPtr FindEditor(int process) {
        IntPtr best = IntPtr.Zero;
        int biggest = 0;
        WindowVisitor inspect = delegate(IntPtr window, IntPtr arg) {
            uint pid;
            GetWindowThreadProcessId(window, out pid);
            if (pid != process || !IsWindowVisible(window)) return true;
            StringBuilder cls = new StringBuilder(256);
            GetClassName(window,cls,cls.Capacity);
            if (!cls.ToString().StartsWith("JUCE_", StringComparison.OrdinalIgnoreCase)) return true;
            Rect r;
            if (!GetWindowRect(window, out r)) return true;
            int area = (r.right - r.left) * (r.bottom - r.top);
            if (area > biggest && r.right-r.left >= 300 && r.bottom-r.top >= 150) {
                best = window;
                biggest = area;
            }
            return true;
        };
        EnumWindows(delegate(IntPtr window, IntPtr arg) {
            uint pid;
            GetWindowThreadProcessId(window, out pid);
            if (pid == process) {
                inspect(window,arg);
                EnumChildWindows(window,inspect,arg);
            }
            return true;
        }, IntPtr.Zero);
        return best;
    }

    public static void Key(IntPtr target, int key) {
        uint pid;
        uint targetThread = GetWindowThreadProcessId(target, out pid);
        uint here = GetCurrentThreadId();
        bool joined = (here != targetThread) && AttachThreadInput(here,targetThread,true);
        try {
            SetForegroundWindow(GetAncestor(target,2));
            SetFocus(target);
            PostMessage(target,0x0100,(IntPtr)key,(IntPtr)1);
            PostMessage(target,0x0101,(IntPtr)key,(IntPtr)unchecked((int)0xc0000001));
        } finally {
            if(joined) AttachThreadInput(here,targetThread,false);
        }
    }

    public static void Capture(IntPtr window, string file) {
        Rect r;
        if (!GetWindowRect(window, out r)) throw new Exception("No editor rectangle");
        using (var bitmap = new Bitmap(r.right-r.left,r.bottom-r.top)) {
            using (var g = Graphics.FromImage(bitmap)) {
                IntPtr dc=g.GetHdc();
                try { PrintWindow(window,dc,2); } finally {g.ReleaseHdc(dc);}
            }
            var colors = new HashSet<int>();
            for(int y=8;y<bitmap.Height;y+=9)
                for(int x=8;x<bitmap.Width;x+=9) colors.Add(bitmap.GetPixel(x,y).ToArgb());
            if(colors.Count<12) throw new Exception("Editor capture did not contain a rendered surface, colors="+colors.Count);
            bitmap.Save(file,ImageFormat.Png);
        }
    }

    public static double Difference(string first,string second) {
        using (var a=new Bitmap(first)) using(var b=new Bitmap(second)) {
            if(a.Size!=b.Size) return 1;
            int samples=0,different=0;
            for(int y=6;y<a.Height-3;y+=5) for(int x=6;x<a.Width-3;x+=5) {
                Color p=a.GetPixel(x,y), q=b.GetPixel(x,y);
                samples++;
                if(Math.Abs(p.R-q.R)+Math.Abs(p.G-q.G)+Math.Abs(p.B-q.B)>42) different++;
            }
            return (double)different/Math.Max(1,samples);
        }
    }
}
