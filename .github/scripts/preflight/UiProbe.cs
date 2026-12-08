using System;
using System.Runtime.InteropServices;
using System.Threading;
public static class UiProbe {
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int left, top, right, bottom; }
    [StructLayout(LayoutKind.Sequential)] public struct POINT { public int x, y; }
    [DllImport("user32.dll")] static extern bool GetClientRect(IntPtr h, out RECT r);
    [DllImport("user32.dll")] static extern bool ClientToScreen(IntPtr h, ref POINT p);
    [DllImport("user32.dll")] static extern bool ScreenToClient(IntPtr h, ref POINT p);
    [DllImport("user32.dll")] static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] static extern bool SetCursorPos(int x,int y);
    [DllImport("user32.dll")] static extern void mouse_event(uint flags,uint dx,uint dy,uint data,UIntPtr extra);
    public static int Width(IntPtr h){RECT r;if(!GetClientRect(h,out r))throw new Exception("GetClientRect");return r.right;}
    public static int Height(IntPtr h){RECT r;if(!GetClientRect(h,out r))throw new Exception("GetClientRect");return r.bottom;}
    public static void Wheel(IntPtr h,double fx,double fy,int delta) {
        var p=new POINT{x=(int)Math.Round(fx*Width(h)),y=(int)Math.Round(fy*Height(h))};
        if(!ClientToScreen(h,ref p))throw new Exception("ClientToScreen");
        if(!SetCursorPos(p.x,p.y))throw new Exception("SetCursorPos");
        // Real OS wheel input at the pointer, rather than posting WM_MOUSEWHEEL to the editor.
        mouse_event(0x0800,0,0,(uint)delta,UIntPtr.Zero);
    }
    public static double[] CenterAsClientFraction(IntPtr h,double left,double top,double width,double height) {
        var p=new POINT{x=(int)Math.Round(left+width/2),y=(int)Math.Round(top+height/2)};
        if(!ScreenToClient(h,ref p))throw new Exception("ScreenToClient");
        return new[]{p.x/(double)Width(h),p.y/(double)Height(h)};
    }
}
