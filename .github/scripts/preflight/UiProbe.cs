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
        SetCursorPos(p.x,p.y);
        // WM_MOUSEWHEEL expects wheel displacement in high word, and screen coordinates.
        int w=(delta<<16); int xy=((p.y & 0xffff)<<16)|(p.x&0xffff);
        PostMessage(h,0x020A,(IntPtr)w,(IntPtr)xy);
    }
    public static void DoubleClick(IntPtr h,double fx,double fy) {
        PackageGui.Click(h,fx,fy);
        Thread.Sleep(110);
        PackageGui.Click(h,fx,fy);
    }
    public static double[] CenterAsClientFraction(IntPtr h,double left,double top,double width,double height) {
        var p=new POINT{x=(int)Math.Round(left+width/2),y=(int)Math.Round(top+height/2)};
        if(!ScreenToClient(h,ref p))throw new Exception("ScreenToClient");
        return new[]{p.x/(double)Width(h),p.y/(double)Height(h)};
    }
}
