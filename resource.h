//{{NO_DEPENDENCIES}}
// Microsoft Visual C++ generated include file.
// Used by 4More.rc
// 4More Build 18.24
//
#define IDS_APP_TITLE                   103

#define IDD_ABOUTBOX                    103
#define IDD_GOTO                        129
#define IDD_FINDBYTES                   130
#define IDD_WRAPWIDTH                   131
#define ID_ABOUT                        104
#define ID_EXIT                         105
#define IDI_MY4MORE                     107
#define IDC_MY4MORE                     109
#define ID_COPY                         32771
#define ID_SELECTALL                    32774
#define ID_FIND                         32783
#define ID_FINDNEXT                     32784
// The view IDs must stay consecutive: ID_VIEW_ANSI + iView is the command ID
// of every view, in the same order as the VIEW_* enum in 4More.cpp.
#define ID_VIEW_ANSI                    32785
#define ID_VIEW_UTF8                    32786
#define ID_VIEW_UNICODE                 32787
#define ID_VIEW_HEX                     32788
#define ID_VIEW_UTF16BE                 32789
#define ID_VIEW_EBCDIC                  32790
#define ID_FILE_OPEN                    32791
#define ID_FILE_VIEWCLIP                32792
#define ID_FILE_ADS                     32793
#define ID_EDIT_BOOKMARK                32794
#define ID_EDIT_NEXTBOOKMARK            32795
#define ID_EDIT_PREVBOOKMARK            32796
#define ID_SEARCH_GOTO                  32797
#define ID_SEARCH_BYTES                 32798
#define ID_VIEW_NEXTPAGE                32799
#define ID_VIEW_PREVPAGE                32800
#define ID_VIEW_REFRESH                 32801
#define ID_VIEW_TAIL                    32802
#define ID_VIEW_LINENUMS                32803
#define ID_VIEW_WRAP                    32804
#define ID_VIEW_FONTPLUS                32805
#define ID_VIEW_FONTMINUS               32806
// V4: new view features (greenbar, ruler, wrap-to-width)
#define ID_VIEW_GREENBAR                32817
#define ID_VIEW_RULER                   32818
#define ID_VIEW_WRAPWIDTH               32819
// 5.8: opciones nuevas del menú View (banda de la línea actual, ESC to Exit)
#define ID_VIEW_HILITE                  32820
#define ID_VIEW_ESCEXIT                 32821
// 6.00 high-priority features
#define ID_COPY_APPEND                  32822
#define ID_COPY_COLUMN                  32823
#define ID_FIND_REGEX                   32824
#define ID_FIND_ALL                     32825
#define ID_VIEW_FREEZECOLS              32826
#define ID_VIEW_CSV                     32827
#define ID_VIEW_IMAGE                   32952   // 13.00: View > Mode > Image
#define ID_IMG_FIT                      32953   // Image context: Fit to window
#define ID_IMG_100                      32954   // Image context: Actual size 100%
#define ID_FILE_PRINT                   32828
#define ID_HELP_CMDLINE                 32830
#define ID_HELP_SHORTCUTS               32960   // Help > Shortcuts...
#define ID_VIEW_MODE_TEXT               32831
// Recent Files (2.96): bloque contiguo de 10 IDs dinámicos, resuelto antes del switch WM_COMMAND (no hay case estático para ellos).
#define ID_FILE_RECENT_FIRST            32807
#define ID_FILE_RECENT_LAST             (ID_FILE_RECENT_FIRST + 9)
// 6.18: UTF-32 views, whitespace, theme, extra ANSI code pages (their own commands: the ID_VIEW_ANSI.. block is full)
#define ID_VIEW_UTF32LE                 32832
#define ID_VIEW_UTF32BE                 32833
#define ID_VIEW_WHITESPACE              32834
#define ID_THEME_AUTO                   32835
#define ID_THEME_LIGHT                  32836
#define ID_THEME_DARK                   32837
#define ID_THEME_BORLAND                32838   // Options > Theme > Borland (DOS blue editor)
#define IDC_ABOUT_VERSION               1101
#define IDC_ABOUT_BUILD                 1102
#define IDC_ABOUT_COMPILER              1103
#define IDC_GOTO_LINE                   1104
#define IDC_GOTO_OFFS                   1105
#define IDC_GOTO_COMBO                  1106   // 18.21: the Go To pattern history combo (was IDC_GOTO_EDIT, a plain edit — [GotoHistory] existed since 14.02 but was never shown)
#define IDC_BYTES_COMBO                 1107   // 18.21: the Find Bytes pattern history combo (was IDC_BYTES_EDIT)
#define IDC_BYTES_HEX                   1108
// 5.9.13: the Wrap Width dialog's own edit (the dialog used IDD_GOTO's
// controls, showing a wrong caption and stray radio buttons, since V4)
#define IDC_WRAP_COLS                   1109
#define IDC_FREEZE_COLS                 1110
#define IDD_FREEZECOLS                  132
#define IDC_STATIC                      -1

// 6.22: whole-file find, filter, highlight-all, export, hash, properties,
// statistics, character inspector, copy-as (hex), jump list
#define ID_FILE_EXPORT                  32861   // File > Export View... (Ctrl+E)
#define ID_FILE_PROPERTIES              32863   // File > Properties
// 7.03: ID_FILE_HASH (32862) is GONE — Properties has owned hashing since
// 7.00 and no menu item referenced the alias any more.
#define ID_SEARCH_STATS                 32864   // Search > Statistics...
#define ID_INSPECT_CHAR                 32865   // Search > Character at Caret (Ctrl+Q)
#define ID_OPTIONS_FILTER               32866   // Options > Filter Lines (Ctrl+Shift+G)
#define ID_OPTIONS_HILITEALL            32867   // Options > Highlight Matches
#define ID_OPTIONS_CTXMENU              32929   // Options > Context Menu / Send To
#define ID_FILE_LISTER                  32930   // File > Lister
#define ID_COPY_CARRAY                  32868   // hex: Copy as C/C++ array
#define ID_COPY_B64                     32869   // hex: Copy as Base64 (RFC 4648)
#define IDD_EXPORT                      133
#define IDC_EXPORT_PAGE                 1111
#define IDC_EXPORT_ALL                  1112
// 6.23: more hex "Copy as" formats
#define ID_COPY_ASMARRAY                32870
#define ID_COPY_PHPARRAY                32871
#define ID_COPY_JSARRAY                 32872
#define ID_COPY_PYARRAY                 32873
// Extra language arrays + Base64 family
#define ID_COPY_PASCALARRAY             32889
#define ID_COPY_JSONARRAY               32890
#define ID_COPY_JAVAARRAY               32891
#define ID_COPY_RUSTARRAY               32892
#define ID_COPY_GOARRAY                 32893
#define ID_COPY_CSHARPARRAY             32894
#define ID_COPY_SWIFTARRAY              32895
#define ID_COPY_KOTLINARRAY             32896
#define ID_COPY_RUBYARRAY               32897
#define ID_COPY_B64URL                  32898
#define ID_COPY_B64MIME                 32899
#define ID_COPY_DATAURI                 32900
#define ID_COPY_BASE32                  32901
#define ID_COPY_HEXSTR                  32902
#define ID_COPY_BASICARRAY              32903   // hex: Copy as Basic/VB array
#define ID_COPY_SQLARRAY                32904
#define ID_COPY_HTMLARRAY               32905
#define ID_COPY_LOGARRAY                32906
// Syntax Highlight (View): consecutive, ID_SYN_NONE + index, alpha order after None
#define ID_SYN_NONE                     32910
#define ID_SYN_ASM                      32911
#define ID_SYN_BASIC                    32912
#define ID_SYN_CPP                      32913
#define ID_SYN_CSHARP                   32914
#define ID_SYN_GO                       32915
#define ID_SYN_HTML                     32916
#define ID_SYN_JAVA                     32917
#define ID_SYN_JS                       32918
#define ID_SYN_JSON                     32919
#define ID_SYN_KOTLIN                   32920
#define ID_SYN_LOG                      32921
#define ID_SYN_PASCAL                   32922
#define ID_SYN_PHP                      32923
#define ID_SYN_PYTHON                   32924
#define ID_SYN_RUBY                     32925
#define ID_SYN_RUST                     32926
#define ID_SYN_SQL                      32927
#define ID_SYN_SWIFT                    32928
// 18.15: ID_SYN_FIRST / ID_SYN_LAST removed — declared, never used (the syntax
// radio group walks kSynMenuIds in 4More.cpp instead).
// 6.24
#define ID_SEARCH_FINDINFILES           32874   // Search > Find in Files...
#define ID_HEX_BPL8                     32876
#define ID_HEX_BPL16                    32877
#define ID_HEX_BPL32                    32878
#define ID_HEX_GRP1                     32879
#define ID_HEX_GRP2                     32880
#define ID_HEX_GRP4                     32881
#define ID_HEX_GRP8                     32882
#define ID_VIEW_SPLIT                   32883   // View > Split View
#define ID_FILE_EXPORTSEL               32884   // File > Export Selection (also radio in export dlg)
#define ID_FILE_COMPARE                 32885   // File > Compare with...
#define ID_COMPARE_NEXT                 32886   // Next difference
#define ID_COMPARE_PREV                 32887   // Previous difference
#define ID_FIND_PREV                    32888   // Edit > Find More > Find Previous (Shift+F3)
#define IDD_FINDINFILES                 134
#define IDD_COMPARE                     135
#define IDC_CMP_LIST                    1118
#define IDC_JSONTREE                    1158   // 17.02: the structured TreeView child id (was sharing IDC_MY4MORE)
#define IDC_CMP_PREVIEW                 1119
#define IDC_CMP_GO                      1120
#define IDC_CMP_NEXT                    1121
#define IDC_CMP_PREV                    1122
#define IDC_CMP_MODE_BYTES              1123
#define IDC_CMP_MODE_LINES              1124
#define IDC_FIF_PATTERN                 1113
#define IDC_FIF_FOLDER                  1114
#define IDC_FIF_SUBDIRS                 1115
#define IDC_FIF_BROWSE                  1116
#define IDC_EXPORT_SEL                  1117

// 9.01: CSV table columns (F6/F7/F8; in the Lister the same keys sort Name/Size/Date)
#define ID_CSV_SORT                     32931   // sort by the column under the caret (asc > desc > off)
#define ID_CSV_FILTER                   32932   // filter rows by the column under the caret
#define ID_CSV_CLEAR                    32933   // clear sort + filter
#define ID_CSV_HEADER                   32934   // first row is the header (toggle)

// 11.00: document tabs (File > New Tab / Close Tab; Ctrl+T / Ctrl+W)
#define ID_FILE_NEWTAB                  32935   // open a new tab showing the Lister
#define ID_FILE_CLOSETAB                32936   // close the selected tab

// 11.01: Preferences + session + Find in Files results
#define ID_OPTIONS_PREFERENCES          32937   // Options > Preferences (first item)
#define ID_OPTIONS_LOADSESSION          32938   // Options > Load Session on Start

// 11.06: IDD_FIFRESULTS is gone — the search fields and the results list now
// share one modeless dialog (IDD_FINDINFILES).
#define IDD_PREFERENCES                 137     // Preferences shell (tab control)
#define IDD_PREFPAGE_VIEW               138     // Preferences: View page
#define IDD_PREFPAGE_BEHAVIOR           139     // Preferences: Behavior page
#define IDD_PREFPAGE_CSV                140     // Preferences: CSV page
#define IDD_PREFPAGE_COLORS             141     // Preferences: Colors page

#define IDC_FIF_LIST                    1125    // the result lines (path:line: snippet)
#define IDC_FIF_SUMMARY                 1126    // "N matches in M files (capped at K)"
#define IDC_FIF_MATCHCASE               1128    // 11.06: the merged dialog's own Match case checkbox
#define IDC_PREF_TAB                    1127    // the Preferences category listbox
#define IDC_PREF_BTNRESET               1129    // colors: back to the theme defaults
#define IDC_PREF_TABW                   1130    // tab width edit
#define IDC_PREF_FONTSIZE               1131    // font size combo
#define IDC_PREF_HEXBPL                 1132    // hex bytes-per-line combo
#define IDC_PREF_HEXGROUP               1133    // hex group combo
#define IDC_PREF_SYNTAX                 1134    // syntax language combo
#define IDC_PREF_SCALE                  1135    // 16.00: global window scale combo
#define ID_PREF_REOPENLAST              1159    // ReopenLastFile (18.16: was 1135 - IDC_PREF_SCALE owns 1135; 18.17: was 1158 - IDC_JSONTREE owns 1158; one id per define)
#define ID_PREF_REMEMBERPOS             1136    // RememberPosition
#define ID_PREF_PREFETCH                1137    // Prefetch
#define ID_PREF_WATCH                   1138    // WatchChanges
#define ID_PREF_TAILJUMP                1139    // TailJumpFirst
#define ID_PREF_WHOLEWORD               1140    // Find whole-word default
#define ID_PREF_THEME                   1141    // theme combo
#define ID_PREF_LANG                    1146    // 17.10: language combo (Auto/English/catalogues)
#define ID_PREF_MINTOTRAY               1148    // Minimize to system tray
#define ID_TRAY_OPEN                    32950   // tray context: Open (not in ID_SYN_* range)
#define ID_TRAY_EXIT                    32951   // tray context: Exit
#define ID_VIEW_WS7                     32961   // 13.54: View > Encoding > WS/VDE (7-bit, strip bit 8) — own ID like the UTF-32 views (the ANSI..EBCDIC block is full)
#define ID_PREF_CLRWINDOW               1142    // colors page pickers
#define ID_PREF_CLRTEXT                 1143
#define ID_PREF_CLRGREEN                1144
#define ID_PREF_CLRGUTTER               1145

// 14.02: P1.5 Always on top / P1.2 mark manager / P1.6 copy listing / P1.3 document view
#define ID_VIEW_TOPMOST                 32962   // View > Always on Top
#define ID_EDIT_BOOKMARKS               32963   // Edit > Bookmarks... (manager dialog)
#define ID_LISTER_COPYLIST              32964   // Lister context: Copy listing
#define ID_LISTER_COPYLIST_TAGGED       32965   // Lister context: Copy tagged listing
#define ID_VIEW_DOCXML                  32966   // toggle document text <-> raw XML
#define ID_OPTIONS_NOIFILTER            32967   // Options > Disable IFilter
#define ID_HELP_CHECKUPD                32968   // 15.11: Help > Check for New Version (manual check + download)
#define ID_PREF_UPDCHK                  1153    // 15.11: Preferences > Behavior: automatically check for updates
#define ID_PREF_PEEK                    1154    // 18.27: Preferences > Behavior: Integrate in Windows Explorer (the Peek gesture)

// 17.00: Syntax Highlight grows INI / Markdown / PowerShell / Shell. The menu
// stays alphabetical AFTER None, so the enum and the keyword tables follow it.
#define ID_SYN_INI                      32969
#define ID_SYN_MARKDOWN                 32970
#define ID_SYN_POWERSHELL               32971
#define ID_SYN_SHELL                    32972
#define ID_VIEW_PRESENT                 32973   // 17.00: View > Presentation Mode (one shortcut hides every chrome)
#define ID_CSV_NUMFMT                   32974   // 17.00: CSV number format on the caret column
#define ID_VIEW_JSONTREE                32975   // 17.00: JSON collapsible tree (View > Mode)
#define ID_VIEW_XMLTREE                 32976   // 17.02: XML collapsible tree (View > Mode > Structured)

// 18.00: Lister view modes + column selector + tab context + split sync
#define ID_LV_VIEW_DETAILS              32980
#define ID_LV_VIEW_LIST                 32981
#define ID_LV_VIEW_SMALLICON            32982
#define ID_LV_VIEW_LARGEICON            32983
#define ID_LV_COL_NAME                  32984
#define ID_LV_COL_EXT                   32985
#define ID_LV_COL_SIZE                  32986
#define ID_LV_COL_DATE                  32987
#define ID_LV_COL_TIME                  32988
#define ID_LV_COL_ATTR                  32989
#define ID_LV_COL_RESET                 32990
#define ID_TAB_CLOSE                    32991
#define ID_TAB_CLOSE_OTHERS             32992
#define ID_TAB_CLOSE_RIGHT              32993
#define ID_TAB_CLOSE_ALL                32994
#define ID_VIEW_SPLIT_SYNC              32995   // View > Split View > Synchronize Scroll
// 18.15: ID_STATUS_ENC / ID_STATUS_PCT removed — never referenced; the status-
// bar click handler routes EVERY part to ID_STATUS_CRC (18.12) so no per-part
// dispatch exists.
#define ID_STATUS_CRC                   32998
// 18.10
#define ID_HEX_UNIT_OFF                 33000
#define ID_HEX_UNIT_WORD                33001
#define ID_HEX_UNIT_DWORD               33002
#define ID_CSV_EXPORT_VIEW              33003   // export filtered/sorted CSV view
// 18.15: ID_FIND_CLEARHIST removed — a command that was never wired (a
// "Clear Find History" feature that never shipped). The [FindHistory]/
// [BytesHistory]/[GotoHistory]/[FifHistory] sections are rewritten by
// HistSaveSection on every exit, so stale entries die on their own.

#define IDD_FIND                        143     // 17.00: own Find dialog (history combobox)
#define IDC_FIND_COMBO                  1154
#define IDC_FIND_CASE                   1155
#define IDC_FIND_WORD                   1156
#define IDC_FIND_REGEX                  1157

// 18.24: Edit > Decode — the Enter/Space content-decode chain gains menus.
// AUTO is the menu spelling of the Enter step (DecStep), RESET shows the
// original document again (DecRewind), the ten formats force one decode of
// whatever the chain is showing (DecApplyFormat). The command IDs map to the
// DECFMT_* enum through kDecCmdFmt in 4More.cpp — one table, the menu order.
#define ID_DECODE_AUTO                  33004
#define ID_DECODE_RESET                 33005
#define ID_DECODE_BASE64                33006
#define ID_DECODE_B64URL                33007
#define ID_DECODE_QP                    33008
#define ID_DECODE_HEX                   33009
#define ID_DECODE_PERCENT               33010
#define ID_DECODE_UU                    33011
#define ID_DECODE_XX                    33012
#define ID_DECODE_YENC                  33013
#define ID_DECODE_A85                   33014
#define ID_DECODE_PEM                   33015

// 18.24: the Lister / archive context commands moved here from 4More.cpp —
// Edit > File Operations puts the file commands ON THE BAR (.rc), so the RC
// compiler needs the names (the .rc only sees resource.h). Hand-assigned
// 50xxx stream, outside _APS_NEXT_COMMAND_VALUE (32xxx); the values are the
// ones the context dispatch has always used — one ID per command everywhere.
#define ID_LV_OPEN                      50100
#define ID_LV_VIEW                      50101
#define ID_LV_MASK                      50102
#define ID_LV_TAG                       50103
#define ID_LV_TAGMATCH                  50104
#define ID_LV_CLEARTAGS                 50105
#define ID_LV_SORTNAME                  50106
#define ID_LV_SORTSIZE                  50107
#define ID_LV_SORTDATE                  50108
#define ID_LV_REFRESH                   50109
#define ID_LV_RENAME                    50110
#define ID_LV_OPENWITH                  50111
#define ID_LV_COPYTO                    50112
#define ID_LV_MOVETO                    50113
#define ID_LV_NEWFOLDER                 50114
#define ID_LV_DELETE                    50115
#define ID_LV_EXTRACTTO                 50116
#define ID_LV_CUT                       50117
#define ID_LV_COPY                      50118
#define ID_LV_PASTE                     50119

// 18.21: the prompt's own template + its edit (was IDD_GOTO + IDC_GOTO_EDIT
// with the radios hidden at open time), and the Find in Files history combo
// (IDC_FIF_PATTERN — the same ID it always had, a CBS_DROPDOWN now).
#define IDD_PROMPT                      144
#define IDC_PROMPT_EDIT                 1160

#define IDD_BOOKMARKS                   142     // Bookmarks manager dialog
#define IDC_BM_LIST                     1149
#define IDC_BM_GOTO                     1150
#define IDC_BM_DELETE                   1151
#define IDC_BM_CLEAR                    1152

// Next default values for new objects
// 
#ifdef APSTUDIO_INVOKED
#ifndef APSTUDIO_READONLY_SYMBOLS
#define _APS_NO_MFC                     1
#define _APS_NEXT_RESOURCE_VALUE        144
#define _APS_NEXT_COMMAND_VALUE         33016
#define _APS_NEXT_CONTROL_VALUE         1160
#define _APS_NEXT_SYMED_VALUE           110
#endif
#endif
