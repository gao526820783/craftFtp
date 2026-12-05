import time, ctypes, struct
from ctypes import wintypes
u32=ctypes.windll.user32; k32=ctypes.windll.kernel32
u32.SendMessageW.restype=ctypes.c_long
u32.SendMessageW.argtypes=[wintypes.HWND,wintypes.UINT,wintypes.WPARAM,wintypes.LPARAM]
WM_COMMAND=0x0111; LVM_FIRST=0x1000; LVM_GETITEMCOUNT=LVM_FIRST+4; LVM_GETNEXTITEM=LVM_FIRST+12; LVM_SETITEMSTATE=LVM_FIRST+43
LVNI_SELECTED=0x0002; LVIS_SELECTED=0x0002
def findw(cls):
    return u32.FindWindowW(cls,None)
def chid(h):
    return u32.GetDlgCtrlID(h)
# find file list: child with ctrl id IDC_FILELIST = 1101
IDC_FILELIST=2003; IDC_LOCAL=2002; IDC_QUEUE=2004
mh=findw("CraftFtpMain")
if not mh:
    print("main window not found"); raise SystemExit(1)
def enum(h):
    res=[]
    U32=ctypes.windll.user32
    U32.EnumChildWindows.restype=wintypes.BOOL
    WNDENUM=ctypes.WINFUNCTYPE(wintypes.BOOL,wintypes.HWND,wintypes.LPARAM)
    def cb(hc,lp):
        res.append(hc); return True
    U32.EnumChildWindows(h,WNDENUM(cb),0)
    return res
fl=0
for c in enum(mh):
    cid=u32.GetDlgCtrlID(c)
    if cid==IDC_FILELIST: fl=c; break
if not fl: print("filelist not found"); raise SystemExit(1)
print("filelist", fl)
cnt=u32.SendMessageW(fl,LVM_GETITEMCOUNT,0,0)
print("items",cnt)
if cnt<1:
    print("no items"); raise SystemExit(1)
# select item 0
class LVITEM(ctypes.Structure):
    _fields_=[("mask",wintypes.UINT),("iItem",ctypes.c_int),("iSubItem",ctypes.c_int),("state",wintypes.UINT),("stateMask",wintypes.UINT),("pszText",wintypes.LPWSTR),("cchTextMax",ctypes.c_int),("iImage",ctypes.c_int),("lParam",wintypes.LPARAM)]
mask=0x00000010|0x00000020|0x00000040|0x00000080|0x00000100|0x00000200|0x00000400|0x00000800|0x00002000
it=LVITEM()
it.mask=mask
it.iItem=0
it.state=LVIS_SELECTED
it.stateMask=LVIS_SELECTED
r=u32.SendMessageW(fl,LVM_SETITEMSTATE,0,ctypes.addressof(it))
print("set sel ret",r)
sel=u32.SendMessageW(fl,LVM_GETNEXTITEM,-1,LVNI_SELECTED)
print("selected idx",sel)
if sel<0:
    print("selection failed"); raise SystemExit(1)
IDC_DOWNLOAD=3004
u32.SendMessageW(mh,WM_COMMAND,IDC_DOWNLOAD,0)
print("IDC_DOWNLOAD sent")
