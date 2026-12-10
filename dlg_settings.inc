// ---- Dialog helper: flatten OK/Cancel buttons for consistent modern look ----
static void flattenDlgButtons(HWND dlg){
    LONG_PTR ids[]={IDOK, IDCANCEL};
    for(LONG_PTR id : ids){
        HWND btn=GetDlgItem(dlg, (int)id);
        if(btn){
            LONG_PTR style=GetWindowLongPtrW(btn, GWL_STYLE);
            SetWindowLongPtrW(btn, GWL_STYLE, style | BS_FLAT);
        }
    }
}
// ---- Options / Preferences / Transfer / SOCKS / SFTP dialog procedures ----
static INT_PTR CALLBACK optionsDlgProc(HWND dlg,UINT m,WPARAM wp,LPARAM){
    switch(m){
        case WM_INITDIALOG:{
            flattenDlgButtons(dlg);
            // V-01: localize settings/options dialog text per language.
            DlgSetCaption(dlg,DK_OPTIONS_TITLE);
            SetDlgItemTextW(dlg,2007,DW(DK_CHARSET).c_str());
            SetDlgItemTextW(dlg,2008,DW(DK_XFERMODE).c_str());
            SetDlgItemTextW(dlg,2009,DW(DK_OVERWRITE).c_str());
            SetDlgItemTextW(dlg,2010,DW(DK_CONCURRENT).c_str());
            SetDlgItemTextW(dlg,2005,DW(DK_PASV).c_str());
            SetDlgItemTextW(dlg,2006,DW(DK_VERIFY_TLS).c_str());
            SetDlgItemTextW(dlg,IDOK,DW(DK_OK).c_str());
            SetDlgItemTextW(dlg,IDCANCEL,DW(DK_CANCEL).c_str());
            HWND e=GetDlgItem(dlg,2001);
            for(int i=0;i<3;i++) SendMessageW(e,CB_ADDSTRING,0,(LPARAM)DW(DK_ENC_UTF8+i).c_str());
            SendMessageW(e,CB_SETCURSEL,g_remoteEnc,0);
            HWND md=GetDlgItem(dlg,2002);
            for(int i=0;i<2;i++) SendMessageW(md,CB_ADDSTRING,0,(LPARAM)DW(DK_MODE_BINARY+i).c_str());
            SendMessageW(md,CB_SETCURSEL,g_xferMode,0);
            HWND ov=GetDlgItem(dlg,2003);
            for(int i=0;i<4;i++) SendMessageW(ov,CB_ADDSTRING,0,(LPARAM)DW(DK_OVW_ASK+i).c_str());
            SendMessageW(ov,CB_SETCURSEL,g_overwritePolicy,0);
            HWND cc=GetDlgItem(dlg,2004);
            for(int i=1;i<=10;i++){ char b[8]; sprintf(b,"%d",i); SendMessageA(cc,CB_ADDSTRING,0,(LPARAM)b); }
            SendMessageA(cc,CB_SETCURSEL,g_maxConcurrent-1,0);
            CheckDlgButton(dlg,2005,g_pasvMode?BST_CHECKED:BST_UNCHECKED);
            CheckDlgButton(dlg,2006,g_verifyTls?BST_CHECKED:BST_UNCHECKED);
            return TRUE; }
        case WM_COMMAND:
            if(LOWORD(wp)==IDOK){
                g_remoteEnc=(int)SendMessageA(GetDlgItem(dlg,2001),CB_GETCURSEL,0,0);
                g_xferMode=(int)SendMessageA(GetDlgItem(dlg,2002),CB_GETCURSEL,0,0);
                g_overwritePolicy=(int)SendMessageA(GetDlgItem(dlg,2003),CB_GETCURSEL,0,0);
                g_maxConcurrent=(int)SendMessageA(GetDlgItem(dlg,2004),CB_GETCURSEL,0,0)+1;
                g_pasvMode=IsDlgButtonChecked(dlg,2005)==BST_CHECKED?1:0;
                g_verifyTls=IsDlgButtonChecked(dlg,2006)==BST_CHECKED?1:0;
                saveAppSettings();
                logLine("Options saved.");
                EndDialog(dlg,IDOK); return TRUE; }
                        if(LOWORD(wp)==IDCANCEL){ EndDialog(dlg,IDCANCEL); return TRUE; }
            break;
        case WM_CLOSE: EndDialog(dlg,IDCANCEL); return TRUE;
    }
    return FALSE;
}
static INT_PTR CALLBACK prefsDlgProc(HWND dlg,UINT m,WPARAM wp,LPARAM){
    switch(m){
        case WM_INITDIALOG:{
            flattenDlgButtons(dlg);
            // V-01: localize preferences dialog per language.
            DlgSetCaption(dlg,DK_PREFS_TITLE);
            SetDlgItemTextW(dlg,3001,DW(DK_SHOWHIDDEN).c_str());
            SetDlgItemTextW(dlg,3002,DW(DK_PRESERVETS).c_str());
            SetDlgItemTextW(dlg,3003,DW(DK_CONFIRMDEL).c_str());
            SetDlgItemTextW(dlg,3004,DW(DK_RESTORESESS).c_str());
            SetDlgItemTextW(dlg,3005,DW(DK_LOGTOFILE).c_str());
            SetDlgItemTextW(dlg,3007,DW(DK_LOGLEVEL).c_str());
            // I-15: transfer notification sound checkboxes
            SetDlgItemTextW(dlg,3008,DW(DK_SOUND_DONE).c_str());
            SetDlgItemTextW(dlg,3009,DW(DK_SOUND_ERROR).c_str());
            // F-01: external editor for Direct Edit.
            SetDlgItemTextW(dlg,3011,DW(DK_EDITOR_PATH).c_str());
            SetDlgItemTextW(dlg,3010,utf8ToWide(g_editorPath).c_str());
            // L-09: UI theme radio buttons
            SetDlgItemTextW(dlg,3012,DW(DK_THEME).c_str());
            SetDlgItemTextW(dlg,3013,DW(DK_THEME_LIGHT).c_str());
            SetDlgItemTextW(dlg,3014,DW(DK_THEME_DARK).c_str());
            CheckRadioButton(dlg,3013,3014,g_theme==1?3014:3013);
            SetDlgItemTextW(dlg,IDOK,DW(DK_OK).c_str());
            SetDlgItemTextW(dlg,IDCANCEL,DW(DK_CANCEL).c_str());
            CheckDlgButton(dlg,3001,g_showHidden?BST_CHECKED:BST_UNCHECKED);
            CheckDlgButton(dlg,3002,g_preserveTs?BST_CHECKED:BST_UNCHECKED);
            CheckDlgButton(dlg,3003,g_confirmDel?BST_CHECKED:BST_UNCHECKED);
            CheckDlgButton(dlg,3004,g_restoreSess?BST_CHECKED:BST_UNCHECKED);
            CheckDlgButton(dlg,3005,g_logToFile?BST_CHECKED:BST_UNCHECKED);
            CheckDlgButton(dlg,3008,g_soundDone?BST_CHECKED:BST_UNCHECKED);
            CheckDlgButton(dlg,3009,g_soundError?BST_CHECKED:BST_UNCHECKED);
            HWND l=GetDlgItem(dlg,3006);
            for(int i=0;i<3;i++) SendMessageW(l,CB_ADDSTRING,0,(LPARAM)DW(DK_LOG_NONE+i).c_str());
            SendMessageW(l,CB_SETCURSEL,g_logLevel,0);
            return TRUE; }
        case WM_COMMAND:
            if(LOWORD(wp)==IDOK){
                g_showHidden=IsDlgButtonChecked(dlg,3001)==BST_CHECKED?1:0;
                g_preserveTs=IsDlgButtonChecked(dlg,3002)==BST_CHECKED?1:0;
                g_confirmDel=IsDlgButtonChecked(dlg,3003)==BST_CHECKED?1:0;
                g_restoreSess=IsDlgButtonChecked(dlg,3004)==BST_CHECKED?1:0;
                g_logToFile=IsDlgButtonChecked(dlg,3005)==BST_CHECKED?1:0;
                g_soundDone=IsDlgButtonChecked(dlg,3008)==BST_CHECKED?1:0;
                g_soundError=IsDlgButtonChecked(dlg,3009)==BST_CHECKED?1:0;
                g_logLevel=(int)SendMessageA(GetDlgItem(dlg,3006),CB_GETCURSEL,0,0);
                {   // F-01: read the external editor path (may be blank = default).
                    wchar_t eb[MAX_PATH]; eb[0]=0;
                    GetDlgItemTextW(dlg,3010,eb,MAX_PATH);
                    g_editorPath=wideToUtf8(eb);
                }
                // L-09: read the selected theme radio.
                { int sel=IsDlgButtonChecked(dlg,3014)==BST_CHECKED?1:0;
                  if(sel!=g_theme){
                      g_theme=sel;
                      rebuildThemeBrushes();   // L-09: 重建系统控件背景刷
                      // 主题改变：让主窗口自绘控件重新取色。
                      if(g_mainHwnd) InvalidateRect(g_mainHwnd,nullptr,TRUE);
                  } }
                saveAppSettings();
                logLine("Preferences saved.");
                EndDialog(dlg,IDOK); return TRUE; }
                        if(LOWORD(wp)==IDCANCEL){ EndDialog(dlg,IDCANCEL); return TRUE; }
            break;
        case WM_CLOSE: EndDialog(dlg,IDCANCEL); return TRUE;
    }
    return FALSE;
}
static INT_PTR CALLBACK xferDlgProc(HWND dlg,UINT m,WPARAM wp,LPARAM){
    switch(m){
        case WM_INITDIALOG:{
            flattenDlgButtons(dlg);
            // V-01: localize transfer settings dialog per language.
            DlgSetCaption(dlg,DK_XFER_TITLE);
            SetDlgItemTextW(dlg,3106,DW(DK_XFERMODE).c_str());
            SetDlgItemTextW(dlg,3107,DW(DK_CONCURRENTX).c_str());
            SetDlgItemTextW(dlg,3103,DW(DK_RESUME).c_str());
            SetDlgItemTextW(dlg,3104,DW(DK_KEEPALIVE).c_str());
            SetDlgItemTextW(dlg,3108,DW(DK_KEEPALIVE_SEC).c_str());
            SetDlgItemTextW(dlg,IDOK,DW(DK_OK).c_str());
            SetDlgItemTextW(dlg,IDCANCEL,DW(DK_CANCEL).c_str());
            HWND md=GetDlgItem(dlg,3101);
            for(int i=0;i<2;i++) SendMessageW(md,CB_ADDSTRING,0,(LPARAM)DW(DK_MODE_BINARY+i).c_str());
            SendMessageW(md,CB_SETCURSEL,g_xferMode,0);
            HWND cc=GetDlgItem(dlg,3102);
            for(int i=1;i<=10;i++){ char b[8]; sprintf(b,"%d",i); SendMessageA(cc,CB_ADDSTRING,0,(LPARAM)b); }
            SendMessageA(cc,CB_SETCURSEL,g_maxConcurrent-1,0);
            CheckDlgButton(dlg,3103,g_resume?BST_CHECKED:BST_UNCHECKED);
            CheckDlgButton(dlg,3104,g_keepAlive?BST_CHECKED:BST_UNCHECKED);
            wchar_t ib[16]; swprintf(ib,16,L"%d",g_keepAliveSec); SetDlgItemTextW(dlg,3105,ib);
            return TRUE; }
        case WM_COMMAND:
            if(LOWORD(wp)==IDOK){
                g_xferMode=(int)SendMessageA(GetDlgItem(dlg,3101),CB_GETCURSEL,0,0);
                g_maxConcurrent=(int)SendMessageA(GetDlgItem(dlg,3102),CB_GETCURSEL,0,0)+1;
                g_resume=IsDlgButtonChecked(dlg,3103)==BST_CHECKED?1:0;
                g_keepAlive=IsDlgButtonChecked(dlg,3104)==BST_CHECKED?1:0;
                wchar_t ib[16]; GetDlgItemTextW(dlg,3105,ib,16);
                g_keepAliveSec=_wtoi(ib); if(g_keepAliveSec<5) g_keepAliveSec=5;
                if(g_keepAliveSec>3600) g_keepAliveSec=3600;
                saveAppSettings();
                logLine("Transfer Settings saved.");
                EndDialog(dlg,IDOK); return TRUE; }
                        if(LOWORD(wp)==IDCANCEL){ EndDialog(dlg,IDCANCEL); return TRUE; }
            break;
        case WM_CLOSE: EndDialog(dlg,IDCANCEL); return TRUE;
    }
    return FALSE;
}
static INT_PTR CALLBACK socksDlgProc(HWND dlg,UINT m,WPARAM wp,LPARAM){
    switch(m){
        case WM_INITDIALOG:{
            flattenDlgButtons(dlg);
            // V-01: localize SOCKS dialog per language.
            DlgSetCaption(dlg,DK_SOCKS_TITLE);
            SetDlgItemTextW(dlg,3206,DW(DK_SOCKSVER).c_str());
            SetDlgItemTextW(dlg,3207,DW(DK_ADDR).c_str());
            SetDlgItemTextW(dlg,3208,DW(DK_PORT).c_str());
            SetDlgItemTextW(dlg,3209,DW(DK_USERNAME).c_str());
            SetDlgItemTextW(dlg,3210,DW(DK_PASSWORD).c_str());
            SetDlgItemTextW(dlg,3211,DW(DK_EXCLUDE).c_str());
            SetDlgItemTextW(dlg,IDOK,DW(DK_OK).c_str());
            SetDlgItemTextW(dlg,IDCANCEL,DW(DK_CANCEL).c_str());
            HWND v=GetDlgItem(dlg,3201);
            for(int i=0;i<4;i++) SendMessageW(v,CB_ADDSTRING,0,(LPARAM)DW(DK_SOCKS_NONE+i).c_str());
            SendMessageW(v,CB_SETCURSEL,g_cfgSocksVer,0);
            SetDlgItemTextW(dlg,3202,utf8ToWide(g_cfgSocksAddr).c_str());
            wchar_t b[16]; swprintf(b,16,L"%d",g_cfgSocksPort); SetDlgItemTextW(dlg,3203,b);
            SetDlgItemTextW(dlg,3204,utf8ToWide(g_cfgSocksUser).c_str());
            SetDlgItemTextW(dlg,3205,utf8ToWide(g_cfgSocksPass).c_str());
            SetDlgItemTextW(dlg,3212,utf8ToWide(g_cfgSocksExclude).c_str());
            return TRUE; }
        case WM_COMMAND:
            if(LOWORD(wp)==IDOK){
                g_cfgSocksVer=(int)SendMessageA(GetDlgItem(dlg,3201),CB_GETCURSEL,0,0);
                wchar_t ab[512]; GetDlgItemTextW(dlg,3202,ab,512); g_cfgSocksAddr=wideToUtf8(ab);
                wchar_t pb[16]; GetDlgItemTextW(dlg,3203,pb,16); g_cfgSocksPort=_wtoi(pb);
                if(g_cfgSocksPort<=0||g_cfgSocksPort>65535) g_cfgSocksPort=1080;
                wchar_t ub[256]; GetDlgItemTextW(dlg,3204,ub,256); g_cfgSocksUser=wideToUtf8(ub);
                wchar_t pw[256]; GetDlgItemTextW(dlg,3205,pw,256); g_cfgSocksPass=wideToUtf8(pw);
                wchar_t eb[512]; GetDlgItemTextW(dlg,3212,eb,512); g_cfgSocksExclude=wideToUtf8(eb);
                saveAppSettings();
                logLine(std::string("SOCKS saved: ")+D(DK_SOCKS_NONE+g_cfgSocksVer));
                EndDialog(dlg,IDOK); return TRUE; }
                        if(LOWORD(wp)==IDCANCEL){ EndDialog(dlg,IDCANCEL); return TRUE; }
            break;
        case WM_CLOSE: EndDialog(dlg,IDCANCEL); return TRUE;
    }
    return FALSE;
}
static INT_PTR CALLBACK sftpDlgProc(HWND dlg,UINT m,WPARAM wp,LPARAM){
    static const wchar_t* cip_rest[]={L"AES-256-CTR",L"AES-128-CTR",L"3DES-CTR"};
    switch(m){
        case WM_INITDIALOG:{
            flattenDlgButtons(dlg);
            // V-01: localize SFTP settings dialog per language.
            DlgSetCaption(dlg,DK_SFTP_TITLE);
            SetDlgItemTextW(dlg,3308,DW(DK_CIPHER).c_str());
            SetDlgItemTextW(dlg,3302,DW(DK_COMPRESS).c_str());
            SetDlgItemTextW(dlg,3303,DW(DK_USEKEY).c_str());
            SetDlgItemTextW(dlg,3309,DW(DK_KEYPATH).c_str());
            SetDlgItemTextW(dlg,3310,DW(DK_JUMPUSER).c_str());
            SetDlgItemTextW(dlg,3311,DW(DK_JUMPHOST).c_str());
            SetDlgItemTextW(dlg,3312,DW(DK_PORT).c_str());
            SetDlgItemTextW(dlg,3315,DW(DK_PKCS11MODULE).c_str());
            SetDlgItemTextW(dlg,3317,DW(DK_BROWSE).c_str());
            SetDlgItemTextW(dlg,3318,DW(DK_USEPKCS11).c_str());
            SetDlgItemTextW(dlg,3321,DW(DK_CACERT).c_str());
            SetDlgItemTextW(dlg,3320,DW(DK_BROWSECERT).c_str());
            SetDlgItemTextW(dlg,IDOK,DW(DK_OK).c_str());
            SetDlgItemTextW(dlg,IDCANCEL,DW(DK_CANCEL).c_str());
            HWND c=GetDlgItem(dlg,3301);
            SendMessageW(c,CB_ADDSTRING,0,(LPARAM)DW(DK_CIPHER_AUTO).c_str());
            for(int i=0;i<3;i++) SendMessageW(c,CB_ADDSTRING,0,(LPARAM)cip_rest[i]);
            SendMessageW(c,CB_SETCURSEL,g_cfgCipher,0);
            CheckDlgButton(dlg,3302,g_cfgSftpCompress?BST_CHECKED:BST_UNCHECKED);
            CheckDlgButton(dlg,3303,g_cfgUseKey?BST_CHECKED:BST_UNCHECKED);
            SetDlgItemTextW(dlg,3304,utf8ToWide(g_cfgKeyPath).c_str());
            // macdonald-15 跳板机字段
            SetDlgItemTextW(dlg,3305,utf8ToWide(g_cfgJumpUser).c_str());
            SetDlgItemTextW(dlg,3306,utf8ToWide(g_cfgJumpHost).c_str());
            { wchar_t pb[16]; swprintf(pb,16,L"%d",g_cfgJumpPort?g_cfgJumpPort:22); SetDlgItemTextW(dlg,3307,pb); }
            // S-04: PKCS#11 模块路径与启用开关
            SetDlgItemTextW(dlg,3316,utf8ToWide(g_cfgPkcs11Path).c_str());
            CheckDlgButton(dlg,3318,g_cfgUsePkcs11?BST_CHECKED:BST_UNCHECKED);
            SetDlgItemTextW(dlg,3319,utf8ToWide(g_cfgCertPath).c_str());
            return TRUE; }
        case WM_COMMAND:
            if(LOWORD(wp)==IDOK){
                g_cfgCipher=(int)SendMessageA(GetDlgItem(dlg,3301),CB_GETCURSEL,0,0);
                if(g_cfgCipher<0||g_cfgCipher>3) g_cfgCipher=0;   // P0: CB_GETCURSEL can return CB_ERR(-1)
                g_cfgSftpCompress=IsDlgButtonChecked(dlg,3302)==BST_CHECKED?1:0;
                g_cfgUseKey=IsDlgButtonChecked(dlg,3303)==BST_CHECKED?1:0;
                wchar_t kb[1024]; GetDlgItemTextW(dlg,3304,kb,1024); g_cfgKeyPath=wideToUtf8(kb);
                // macdonald-15 跳板机字段
                { wchar_t jb[256]; GetDlgItemTextW(dlg,3305,jb,256); g_cfgJumpUser=wideToUtf8(jb);
                  GetDlgItemTextW(dlg,3306,jb,256); g_cfgJumpHost=wideToUtf8(jb);
                  wchar_t pb[16]; GetDlgItemTextW(dlg,3307,pb,16); g_cfgJumpPort=_wtoi(pb); }
                // S-04: PKCS#11 配置
                { wchar_t pb[1024]; GetDlgItemTextW(dlg,3316,pb,1024); g_cfgPkcs11Path=wideToUtf8(pb); }
                g_cfgUsePkcs11=IsDlgButtonChecked(dlg,3318)==BST_CHECKED?1:0;
                { wchar_t cb[1024]; GetDlgItemTextW(dlg,3319,cb,1024); g_cfgCertPath=wideToUtf8(cb); }
                saveAppSettings();
                logLine(std::string("SFTP Settings saved: cipher=")+(g_cfgCipher==0?D(DK_CIPHER_AUTO):wideToUtf8(cip_rest[g_cfgCipher-1])));
                EndDialog(dlg,IDOK); return TRUE; }
            if(LOWORD(wp)==3317){ // S-04: browse for a PKCS#11 module (.dll)
                wchar_t path[MAX_PATH]={0};
                OPENFILENAMEW ofn{}; ofn.lStructSize=sizeof(ofn); ofn.hwndOwner=dlg;
                ofn.lpstrFilter=L"PKCS#11 modules (*.dll)\0*.dll\0All files (*.*)\0*.*\0\0";
                ofn.lpstrFile=path; ofn.nMaxFile=MAX_PATH;
                ofn.lpstrTitle=L"Select PKCS#11 module";
                ofn.Flags=OFN_FILEMUSTEXIST|OFN_HIDEREADONLY;
                if(GetOpenFileNameW(&ofn)) SetDlgItemTextW(dlg,3316,path);
                return TRUE; }
            if(LOWORD(wp)==3320){ // S-05: browse for a CA user certificate
                wchar_t path[MAX_PATH]={0};
                OPENFILENAMEW ofn{}; ofn.lStructSize=sizeof(ofn); ofn.hwndOwner=dlg;
                ofn.lpstrFilter=L"Certificates (*.pub;*cert*)\0*.pub;*cert*\0All files (*.*)\0*.*\0\0";
                ofn.lpstrFile=path; ofn.nMaxFile=MAX_PATH;
                ofn.lpstrTitle=L"Select CA user certificate";
                ofn.Flags=OFN_FILEMUSTEXIST|OFN_HIDEREADONLY;
                if(GetOpenFileNameW(&ofn)) SetDlgItemTextW(dlg,3319,path);
                return TRUE; }
            if(LOWORD(wp)==IDCANCEL){ EndDialog(dlg,IDCANCEL); return TRUE; }
            break;
        case WM_CLOSE: EndDialog(dlg,IDCANCEL); return TRUE;
    }
    return FALSE;
}
