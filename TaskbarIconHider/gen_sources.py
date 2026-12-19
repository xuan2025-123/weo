#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""生成 TaskbarIconHider 多语言资源：Locales.h + locales.json + version.rc。

23 个标准 BCP 47 语言/地区变体，作者署名 Xuanhhx，仓库链接。
复用 weo 仓库既有的 23 语言通用元数据（FileAttrTool/locales.json），
TaskbarIconHider 专属界面文案在本文件 DATA 中逐语言定义。
"""
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
AUTHOR = "Xuanhhx"
REPO = "https://github.com/xuanhhx/taskbariconhider"
APP = "Taskbar Icon Hider"
VERSION_STR = "2.0.0.0"

# 通用字段（来自 weo 既有框架）
COMMON = ['tag', 'lcid', 'name', 'rtl', 'font',
          'menu_lang', 'menu_auto', 'menu_github', 'a_author', 'a_repo',
          'a_ok', 'a_desc', 'menu_about']

# TaskbarIconHider 专属字段，顺序固定
FIELDS = [
    'app_name',            # 任务栏图标收纳工具
    'usage',               # 用法：
    'd_noargs',            # 打开图形界面（无参数）
    'd_gui',               # 打开图形界面
    'd_list',              # 列出当前可操作窗口
    'd_hide_pid',          # 按 PID 隐藏
    'd_hide_name',         # 按进程名隐藏（如 notepad.exe）
    'd_hide_title',        # 按窗口标题隐藏
    'd_restore_pid',       # 按 PID 恢复
    'd_restore_name',      # 按进程名恢复
    'd_restore_title',     # 按窗口标题恢复
    'd_restore_all',       # 恢复全部
    'd_keep',              # 与 --hide 联用：程序驻留托盘并每2秒强制保持隐藏
    'd_help',              # 显示本帮助
    'examples',            # 示例：
    'unknown_arg',         # 未知参数：%s
    'col_title',           # 窗口标题
    'col_proc',            # 进程名
    'col_pid',             # PID
    'col_status',          # 状态
    'msg_total',           # 共 %d 个窗口
    'msg_no_match',        # 未找到匹配的窗口。
    'msg_hidden_n',        # 已隐藏 %d 个窗口。
    'err_resident',        # 创建驻留窗口失败。
    'msg_restored_all',    # 已恢复全部隐藏的图标。
    'msg_restored_pid',    # 已恢复 PID %lu 的隐藏图标。
    'st_normal',           # 正常
    'st_hidden',           # 已隐藏
    'statusbar',           # 共 %d 个窗口  |  已隐藏 %d 个  |  输入格式：PID、进程名(如 notepad.exe)或窗口标题
    'input_label',         # PID / 进程名 / 窗口标题：
    'btn_hide_input',      # 隐藏输入
    'btn_restore_input',   # 恢复输入
    'btn_refresh',         # 刷新列表
    'btn_hide_sel',        # 隐藏选中
    'btn_restore_sel',     # 恢复选中
    'btn_restore_all',     # 恢复全部
    'chk_keep',            # 持续保持隐藏(每2秒)
    'msg_tip',             # 提示（消息框标题）
    'msg_input_hint',      # 请确认输入的是 PID、进程名或窗口标题。
    'msg_no_restore',      # 未找到需要恢复的窗口。
    'tray_show',           # 显示主界面
    'tray_restore_all',    # 恢复全部图标
    'tray_exit_keep',      # 退出（保持隐藏）
    'tray_exit_restore',   # 退出并恢复全部
    'err_main',            # 创建主窗口失败。
    'tray_tip',            # 任务栏图标收纳工具（右键菜单）
]

# 每个语言的专属字段（顺序与 FIELDS 完全一致）
DATA = {
'zh-CN': [
 "任务栏图标收纳工具","用法：","打开图形界面","打开图形界面","列出当前可操作窗口","按 PID 隐藏",
 "按进程名隐藏（如 notepad.exe）","按窗口标题隐藏","按 PID 恢复","按进程名恢复","按窗口标题恢复",
 "恢复全部","与 --hide 联用：程序驻留托盘并每2秒强制保持隐藏","显示本帮助","示例：","未知参数：%s",
 "窗口标题","进程名","PID","状态","共 %d 个窗口","未找到匹配的窗口。","已隐藏 %d 个窗口。",
 "创建驻留窗口失败。","已恢复全部隐藏的图标。","已恢复 PID %lu 的隐藏图标。","正常","已隐藏",
 "共 %d 个窗口  |  已隐藏 %d 个  |  输入格式：PID、进程名(如 notepad.exe)或窗口标题",
 "PID / 进程名 / 窗口标题：","隐藏输入","恢复输入","刷新列表","隐藏选中","恢复选中","恢复全部",
 "持续保持隐藏(每2秒)","提示","请确认输入的是 PID、进程名或窗口标题。","未找到需要恢复的窗口。",
 "显示主界面","恢复全部图标","退出（保持隐藏）","退出并恢复全部","创建主窗口失败。","任务栏图标收纳工具（右键菜单）"],
'zh-TW': [
 "工作列圖示收納工具","用法：","開啟圖形介面","開啟圖形介面","列出目前可操作的視窗","依 PID 隱藏",
 "依處理程序名稱隱藏（如 notepad.exe）","依視窗標題隱藏","依 PID 還原","依處理程序名稱還原","依視窗標題還原",
 "全部還原","與 --hide 搭配使用：程式常駐托盤並每2秒強制保持隱藏","顯示本說明","範例：","未知參數：%s",
 "視窗標題","處理程序","PID","狀態","共 %d 個視窗","找不到符合的視窗。","已隱藏 %d 個視窗。",
 "建立常駐視窗失敗。","已還原所有隱藏的圖示。","已還原 PID %lu 的隱藏圖示。","正常","已隱藏",
 "共 %d 個視窗  |  已隱藏 %d 個  |  輸入格式：PID、處理程序名稱(如 notepad.exe)或視窗標題",
 "PID / 處理程序名稱 / 視窗標題：","隱藏輸入","還原輸入","重新整理清單","隱藏選取","還原選取","全部還原",
 "持續保持隱藏(每2秒)","提示","請確認輸入的是 PID、處理程序名稱或視窗標題。","找不到需要還原的視窗。",
 "顯示主介面","還原所有圖示","結束（保持隱藏）","結束並還原全部","建立主視窗失敗。","工作列圖示收納工具（右鍵選單）"],
'en-US': [
 "Taskbar Icon Hider","Usage:","Open the graphical interface","Open the graphical interface","List all windows that can be operated on","Hide by PID",
 "Hide by process name (e.g. notepad.exe)","Hide by window title","Restore by PID","Restore by process name","Restore by window title",
 "Restore all","Use with --hide: the app stays in the tray and force-hides every 2 seconds","Show this help","Examples:","Unknown argument: %s",
 "Window title","Process","PID","Status","%d window(s)","No matching window found.","Hidden %d window(s).",
 "Failed to create the resident window.","Restored all hidden icons.","Restored hidden icons for PID %lu.","Normal","Hidden",
 "%d window(s)  |  %d hidden  |  Input: PID, process name (e.g. notepad.exe) or window title",
 "PID / process name / window title:","Hide input","Restore input","Refresh list","Hide selected","Restore selected","Restore all",
 "Keep hidden continuously (every 2s)","Tip","Please enter a PID, process name or window title.","No window found to restore.",
 "Show main window","Restore all icons","Exit (keep hidden)","Exit and restore all","Failed to create the main window.","Taskbar Icon Hider (right-click menu)"],
'en-GB': [
 "Taskbar Icon Hider","Usage:","Open the graphical interface","Open the graphical interface","List all windows that can be operated on","Hide by PID",
 "Hide by process name (e.g. notepad.exe)","Hide by window title","Restore by PID","Restore by process name","Restore by window title",
 "Restore all","Use with --hide: the app stays in the tray and force-hides every 2 seconds","Show this help","Examples:","Unknown argument: %s",
 "Window title","Process","PID","Status","%d window(s)","No matching window found.","Hidden %d window(s).",
 "Failed to create the resident window.","Restored all hidden icons.","Restored hidden icons for PID %lu.","Normal","Hidden",
 "%d window(s)  |  %d hidden  |  Input: PID, process name (e.g. notepad.exe) or window title",
 "PID / process name / window title:","Hide input","Restore input","Refresh list","Hide selected","Restore selected","Restore all",
 "Keep hidden continuously (every 2s)","Tip","Please enter a PID, process name or window title.","No window found to restore.",
 "Show main window","Restore all icons","Exit (keep hidden)","Exit and restore all","Failed to create the main window.","Taskbar Icon Hider (right-click menu)"],
'es-ES': [
 "Ocultador de iconos de la barra de tareas","Uso:","Abrir la interfaz gráfica","Abrir la interfaz gráfica","Listar todas las ventanas operables","Ocultar por PID",
 "Ocultar por nombre de proceso (p. ej. notepad.exe)","Ocultar por título de ventana","Restaurar por PID","Restaurar por nombre de proceso","Restaurar por título de ventana",
 "Restaurar todo","Usar con --hide: la app permanece en la bandeja y fuerza el ocultamiento cada 2 segundos","Mostrar esta ayuda","Ejemplos:","Argumento desconocido: %s",
 "Título de ventana","Proceso","PID","Estado","%d ventana(s)","No se encontró ninguna ventana coincidente.","Se ocultaron %d ventana(s).",
 "No se pudo crear la ventana residente.","Se restauraron todos los iconos ocultos.","Se restauraron los iconos ocultos del PID %lu.","Normal","Oculto",
 "%d ventana(s)  |  %d ocultas  |  Entrada: PID, nombre de proceso (p. ej. notepad.exe) o título de ventana",
 "PID / nombre de proceso / título de ventana:","Ocultar entrada","Restaurar entrada","Actualizar lista","Ocultar seleccionados","Restaurar seleccionados","Restaurar todo",
 "Mantener oculto continuamente (cada 2 s)","Consejo","Introduzca un PID, nombre de proceso o título de ventana.","No se encontró ninguna ventana que restaurar.",
 "Mostrar ventana principal","Restaurar todos los iconos","Salir (mantener oculto)","Salir y restaurar todo","No se pudo crear la ventana principal.","Ocultador de iconos de la barra de tareas (menú contextual)"],
'es-419': [
 "Ocultador de iconos de la barra de tareas","Uso:","Abrir la interfaz gráfica","Abrir la interfaz gráfica","Listar todas las ventanas operables","Ocultar por PID",
 "Ocultar por nombre de proceso (p. ej. notepad.exe)","Ocultar por título de ventana","Restaurar por PID","Restaurar por nombre de proceso","Restaurar por título de ventana",
 "Restaurar todo","Usar con --hide: la app permanece en la bandeja y fuerza el ocultamiento cada 2 segundos","Mostrar esta ayuda","Ejemplos:","Argumento desconocido: %s",
 "Título de ventana","Proceso","PID","Estado","%d ventana(s)","No se encontró ninguna ventana coincidente.","Se ocultaron %d ventana(s).",
 "No se pudo crear la ventana residente.","Se restauraron todos los iconos ocultos.","Se restauraron los iconos ocultos del PID %lu.","Normal","Oculto",
 "%d ventana(s)  |  %d ocultas  |  Entrada: PID, nombre de proceso (p. ej. notepad.exe) o título de ventana",
 "PID / nombre de proceso / título de ventana:","Ocultar entrada","Restaurar entrada","Actualizar lista","Ocultar seleccionados","Restaurar seleccionados","Restaurar todo",
 "Mantener oculto continuamente (cada 2 s)","Consejo","Introduzca un PID, nombre de proceso o título de ventana.","No se encontró ninguna ventana que restaurar.",
 "Mostrar ventana principal","Restaurar todos los iconos","Salir (mantener oculto)","Salir y restaurar todo","No se pudo crear la ventana principal.","Ocultador de iconos de la barra de tareas (menú contextual)"],
'pt-PT': [
 "Ocultador de ícones da barra de tarefas","Utilização:","Abrir a interface gráfica","Abrir a interface gráfica","Listar todas as janelas operáveis","Ocultar por PID",
 "Ocultar por nome de processo (p. ex. notepad.exe)","Ocultar por título da janela","Restaurar por PID","Restaurar por nome de processo","Restaurar por título da janela",
 "Restaurar tudo","Usar com --hide: a aplicação fica na bandeja e força a ocultação a cada 2 segundos","Mostrar esta ajuda","Exemplos:","Argumento desconhecido: %s",
 "Título da janela","Processo","PID","Estado","%d janela(s)","Não foi encontrada nenhuma janela correspondente.","Ocultadas %d janela(s).",
 "Falha ao criar a janela residente.","Restaurados todos os ícones ocultos.","Restaurados os ícones ocultos do PID %lu.","Normal","Oculto",
 "%d janela(s)  |  %d ocultas  |  Entrada: PID, nome de processo (p. ex. notepad.exe) ou título da janela",
 "PID / nome de processo / título da janela:","Ocultar entrada","Restaurar entrada","Atualizar lista","Ocultar selecionadas","Restaurar selecionadas","Restaurar tudo",
 "Manter oculto continuamente (a cada 2 s)","Dica","Introduza um PID, nome de processo ou título da janela.","Não foi encontrada nenhuma janela a restaurar.",
 "Mostrar janela principal","Restaurar todos os ícones","Sair (manter oculto)","Sair e restaurar tudo","Falha ao criar a janela principal.","Ocultador de ícones da barra de tarefas (menu de contexto)"],
'pt-BR': [
 "Ocultador de ícones da barra de tarefas","Uso:","Abrir a interface gráfica","Abrir a interface gráfica","Listar todas as janelas operáveis","Ocultar por PID",
 "Ocultar por nome de processo (ex. notepad.exe)","Ocultar por título da janela","Restaurar por PID","Restaurar por nome de processo","Restaurar por título da janela",
 "Restaurar tudo","Usar com --hide: o aplicativo fica na bandeja e força a ocultação a cada 2 segundos","Mostrar esta ajuda","Exemplos:","Argumento desconhecido: %s",
 "Título da janela","Processo","PID","Estado","%d janela(s)","Nenhuma janela correspondente encontrada.","Ocultadas %d janela(s).",
 "Falha ao criar a janela residente.","Restaurados todos os ícones ocultos.","Restaurados os ícones ocultos do PID %lu.","Normal","Oculto",
 "%d janela(s)  |  %d ocultas  |  Entrada: PID, nome de processo (ex. notepad.exe) ou título da janela",
 "PID / nome de processo / título da janela:","Ocultar entrada","Restaurar entrada","Atualizar lista","Ocultar selecionadas","Restaurar selecionadas","Restaurar tudo",
 "Manter oculto continuamente (a cada 2 s)","Dica","Informe um PID, nome de processo ou título da janela.","Nenhuma janela a restaurar encontrada.",
 "Mostrar janela principal","Restaurar todos os ícones","Sair (manter oculto)","Sair e restaurar tudo","Falha ao criar a janela principal.","Ocultador de ícones da barra de tarefas (menu de contexto)"],
'fr-FR': [
 "Masqueur d'icônes de la barre des tâches","Utilisation :","Ouvrir l'interface graphique","Ouvrir l'interface graphique","Lister toutes les fenêtres utilisables","Masquer par PID",
 "Masquer par nom de processus (p. ex. notepad.exe)","Masquer par titre de fenêtre","Restaurer par PID","Restaurer par nom de processus","Restaurer par titre de fenêtre",
 "Tout restaurer","À utiliser avec --hide : l'application reste dans la barre d'état système et force le masquage toutes les 2 secondes","Afficher cette aide","Exemples :","Argument inconnu : %s",
 "Titre de la fenêtre","Processus","PID","État","%d fenêtre(s)","Aucune fenêtre correspondante trouvée.","%d fenêtre(s) masquée(s).",
 "Échec de la création de la fenêtre résidente.","Toutes les icônes masquées ont été restaurées.","Icônes masquées du PID %lu restaurées.","Normal","Masqué",
 "%d fenêtre(s)  |  %d masquée(s)  |  Saisie : PID, nom de processus (p. ex. notepad.exe) ou titre de fenêtre",
 "PID / nom de processus / titre de fenêtre :","Masquer la saisie","Restaurer la saisie","Actualiser la liste","Masquer la sélection","Restaurer la sélection","Tout restaurer",
 "Maintenir masqué en continu (toutes les 2 s)","Astuce","Veuillez saisir un PID, un nom de processus ou un titre de fenêtre.","Aucune fenêtre à restaurer trouvée.",
 "Afficher la fenêtre principale","Restaurer toutes les icônes","Quitter (garder masqué)","Quitter et tout restaurer","Échec de la création de la fenêtre principale.","Masqueur d'icônes de la barre des tâches (menu contextuel)"],
'fr-CA': [
 "Masqueur d'icônes de la barre des tâches","Utilisation :","Ouvrir l'interface graphique","Ouvrir l'interface graphique","Lister toutes les fenêtres utilisables","Masquer par PID",
 "Masquer par nom de processus (p. ex. notepad.exe)","Masquer par titre de fenêtre","Restaurer par PID","Restaurer par nom de processus","Restaurer par titre de fenêtre",
 "Tout restaurer","À utiliser avec --hide : l'application reste dans la barre d'état système et force le masquage toutes les 2 secondes","Afficher cette aide","Exemples :","Argument inconnu : %s",
 "Titre de la fenêtre","Processus","PID","État","%d fenêtre(s)","Aucune fenêtre correspondante trouvée.","%d fenêtre(s) masquée(s).",
 "Échec de la création de la fenêtre résidente.","Toutes les icônes masquées ont été restaurées.","Icônes masquées du PID %lu restaurées.","Normal","Masqué",
 "%d fenêtre(s)  |  %d masquée(s)  |  Saisie : PID, nom de processus (p. ex. notepad.exe) ou titre de fenêtre",
 "PID / nom de processus / titre de fenêtre :","Masquer la saisie","Restaurer la saisie","Actualiser la liste","Masquer la sélection","Restaurer la sélection","Tout restaurer",
 "Maintenir masqué en continu (toutes les 2 s)","Astuce","Veuillez saisir un PID, un nom de processus ou un titre de fenêtre.","Aucune fenêtre à restaurer trouvée.",
 "Afficher la fenêtre principale","Restaurer toutes les icônes","Quitter (garder masqué)","Quitter et tout restaurer","Échec de la création de la fenêtre principale.","Masqueur d'icônes de la barre des tâches (menu contextuel)"],
'de-DE': [
 "Taskbar-Symbol-Leisten-Verstecker","Verwendung:","Grafische Oberfläche öffnen","Grafische Oberfläche öffnen","Alle bedienbaren Fenster auflisten","Nach PID verstecken",
 "Nach Prozessname verstecken (z. B. notepad.exe)","Nach Fenstertitel verstecken","Nach PID wiederherstellen","Nach Prozessname wiederherstellen","Nach Fenstertitel wiederherstellen",
 "Alle wiederherstellen","Mit --hide verwenden: Die App bleibt in der Taskleiste und erzwingt das Verstecken alle 2 Sekunden","Diese Hilfe anzeigen","Beispiele:","Unbekanntes Argument: %s",
 "Fenstertitel","Prozess","PID","Status","%d Fenster","Kein passendes Fenster gefunden.","%d Fenster versteckt.",
 "Fenster für den Aufenthalt konnte nicht erstellt werden.","Alle versteckten Symbole wiederhergestellt.","Versteckte Symbole für PID %lu wiederhergestellt.","Normal","Versteckt",
 "%d Fenster  |  %d versteckt  |  Eingabe: PID, Prozessname (z. B. notepad.exe) oder Fenstertitel",
 "PID / Prozessname / Fenstertitel:","Eingabe verstecken","Eingabe wiederherstellen","Liste aktualisieren","Auswahl verstecken","Auswahl wiederherstellen","Alle wiederherstellen",
 "Dauerhaft versteckt halten (alle 2 s)","Hinweis","Bitte eine PID, einen Prozessnamen oder einen Fenstertitel eingeben.","Kein wiederherzustellendes Fenster gefunden.",
 "Hauptfenster anzeigen","Alle Symbole wiederherstellen","Beenden (versteckt lassen)","Beenden und alle wiederherstellen","Hauptfenster konnte nicht erstellt werden.","Taskbar-Symbol-Leisten-Verstecker (Kontextmenü)"],
'de-CH': [
 "Taskbar-Symbol-Leisten-Verstecker","Verwendung:","Grafische Oberfläche öffnen","Grafische Oberfläche öffnen","Alle bedienbaren Fenster auflisten","Nach PID verstecken",
 "Nach Prozessname verstecken (z. B. notepad.exe)","Nach Fenstertitel verstecken","Nach PID wiederherstellen","Nach Prozessname wiederherstellen","Nach Fenstertitel wiederherstellen",
 "Alle wiederherstellen","Mit --hide verwenden: Die App bleibt in der Taskleiste und erzwingt das Verstecken alle 2 Sekunden","Diese Hilfe anzeigen","Beispiele:","Unbekanntes Argument: %s",
 "Fenstertitel","Prozess","PID","Status","%d Fenster","Kein passendes Fenster gefunden.","%d Fenster versteckt.",
 "Fenster für den Aufenthalt konnte nicht erstellt werden.","Alle versteckten Symbole wiederhergestellt.","Versteckte Symbole für PID %lu wiederhergestellt.","Normal","Versteckt",
 "%d Fenster  |  %d versteckt  |  Eingabe: PID, Prozessname (z. B. notepad.exe) oder Fenstertitel",
 "PID / Prozessname / Fenstertitel:","Eingabe verstecken","Eingabe wiederherstellen","Liste aktualisieren","Auswahl verstecken","Auswahl wiederherstellen","Alle wiederherstellen",
 "Dauerhaft versteckt halten (alle 2 s)","Hinweis","Bitte eine PID, einen Prozessnamen oder einen Fenstertitel eingeben.","Kein wiederherzustellendes Fenster gefunden.",
 "Hauptfenster anzeigen","Alle Symbole wiederherstellen","Beenden (versteckt lassen)","Beenden und alle wiederherstellen","Hauptfenster konnte nicht erstellt werden.","Taskbar-Symbol-Leisten-Verstecker (Kontextmenü)"],
'ja-JP': [
 "タスクバーアイコン非表示ツール","使い方：","グラフィカルインターフェイスを開く","グラフィカルインターフェイスを開く","操作可能なウィンドウを一覧表示","PID で非表示にする",
 "プロセス名で非表示にする（例：notepad.exe）","ウィンドウタイトルで非表示にする","PID で復元する","プロセス名で復元する","ウィンドウタイトルで復元する",
 "すべて復元","--hide と併用：アプリはトレイに常駐し、2秒ごとに強制的に非表示にします","このヘルプを表示","例：","不明な引数：%s",
 "ウィンドウタイトル","プロセス","PID","状態","%d 個のウィンドウ","一致するウィンドウが見つかりません。","%d 個のウィンドウを非表示にしました。",
 "常駐ウィンドウの作成に失敗しました。","非表示のアイコンをすべて復元しました。","PID %lu の非表示アイコンを復元しました。","通常","非表示",
 "%d 個のウィンドウ  |  非表示 %d 個  |  入力形式：PID、プロセス名（例：notepad.exe）またはウィンドウタイトル",
 "PID / プロセス名 / ウィンドウタイトル：","入力を非表示","入力を復元","一覧を更新","選択を非表示","選択を復元","すべて復元",
 "継続して非表示にする（2秒ごと）","ヒント","PID、プロセス名、またはウィンドウタイトルを入力してください。","復元するウィンドウが見つかりません。",
 "メインウィンドウを表示","すべてのアイコンを復元","終了（非表示を維持）","終了してすべて復元","メインウィンドウの作成に失敗しました。","タスクバーアイコン非表示ツール（右クリックメニュー）"],
'ru-RU': [
 "Скрытие значков панели задач","Использование:","Открыть графический интерфейс","Открыть графический интерфейс","Список всех доступных окон","Скрыть по PID",
 "Скрыть по имени процесса (напр. notepad.exe)","Скрыть по заголовку окна","Восстановить по PID","Восстановить по имени процесса","Восстановить по заголовку окна",
 "Восстановить все","Использовать с --hide: приложение остаётся в трее и принудительно скрывает каждые 2 секунды","Показать эту справку","Примеры:","Неизвестный аргумент: %s",
 "Заголовок окна","Процесс","PID","Состояние","%d окно(ок)","Совпадающих окон не найдено.","Скрыто окно(ок): %d.",
 "Не удалось создать резидентное окно.","Все скрытые значки восстановлены.","Восстановлены скрытые значки для PID %lu.","Обычное","Скрыто",
 "%d окно(ок)  |  скрыто %d  |  Ввод: PID, имя процесса (напр. notepad.exe) или заголовок окна",
 "PID / имя процесса / заголовок окна:","Скрыть ввод","Восстановить ввод","Обновить список","Скрыть выбранные","Восстановить выбранные","Восстановить все",
 "Постоянно скрывать (каждые 2 с)","Подсказка","Введите PID, имя процесса или заголовок окна.","Не найдено окон для восстановления.",
 "Показать главное окно","Восстановить все значки","Выход (оставить скрытым)","Выход и восстановить все","Не удалось создать главное окно.","Скрытие значков панели задач (контекстное меню)"],
'ar-SA': [
 "أداة إخفاء أيقونات شريط المهام","الاستخدام:","فتح الواجهة الرسومية","فتح الواجهة الرسومية","سرد كافة النوافذ القابلة للتشغيل","إخفاء حسب PID",
 "إخفاء حسب اسم العملية (مثل notepad.exe)","إخفاء حسب عنوان النافذة","استعادة حسب PID","استعادة حسب اسم العملية","استعادة حسب عنوان النافذة",
 "استعادة الكل","يُستخدم مع --hide: يبقى التطبيق في علبة النظام ويجبر الإخفاء كل ثانيتين","إظهار هذه المساعدة","أمثلة:","وسيط غير معروف: %s",
 "عنوان النافذة","العملية","PID","الحالة","%d نافذة","لم يتم العثور على نافذة مطابقة.","تم إخفاء %d نافذة.",
 "فشل إنشاء النافذة المقيمة.","تمت استعادة كافة الأيقونات المخفية.","تمت استعادة الأيقونات المخفية لـ PID %lu.","عادي","مخفي",
 "%d نافذة  |  %d مخفية  |  الإدخال: PID أو اسم العملية (مثل notepad.exe) أو عنوان النافذة",
 "PID / اسم العملية / عنوان النافذة:","إخفاء الإدخال","استعادة الإدخال","تحديث القائمة","إخفاء المحدد","استعادة المحدد","استعادة الكل",
 "الإبقاء مخفياً باستمرار (كل ثانيتين)","تلميح","يرجى إدخال PID أو اسم عملية أو عنوان نافذة.","لم يتم العثور على نافذة لاستعادتها.",
 "إظهار النافذة الرئيسية","استعادة كافة الأيقونات","خروج (إبقاء مخفي)","خروج واستعادة الكل","فشل إنشاء النافذة الرئيسية.","أداة إخفاء أيقونات شريط المهام (قائمة السياق)"],
'id-ID': [
 "Penyembunyi Ikon Taskbar","Penggunaan:","Buka antarmuka grafis","Buka antarmuka grafis","Daftarkan semua jendela yang dapat dioperasikan","Sembunyikan berdasarkan PID",
 "Sembunyikan berdasarkan nama proses (mis. notepad.exe)","Sembunyikan berdasarkan judul jendela","Pulihkan berdasarkan PID","Pulihkan berdasarkan nama proses","Pulihkan berdasarkan judul jendela",
 "Pulihkan semua","Gunakan dengan --hide: aplikasi tetap di baki dan memaksa penyembunyian setiap 2 detik","Tampilkan bantuan ini","Contoh:","Argumen tidak dikenal: %s",
 "Judul jendela","Proses","PID","Status","%d jendela","Tidak ada jendela yang cocok ditemukan.","%d jendela disembunyikan.",
 "Gagal membuat jendela residen.","Semua ikon tersembunyi telah dipulihkan.","Ikon tersembunyi untuk PID %lu telah dipulihkan.","Normal","Tersembunyi",
 "%d jendela  |  %d tersembunyi  |  Input: PID, nama proses (mis. notepad.exe) atau judul jendela",
 "PID / nama proses / judul jendela:","Sembunyikan input","Pulihkan input","Segarkan daftar","Sembunyikan yang dipilih","Pulihkan yang dipilih","Pulihkan semua",
 "Teruskan menyembunyikan (setiap 2 dtk)","Tips","Masukkan PID, nama proses, atau judul jendela.","Tidak ada jendela yang perlu dipulihkan.",
 "Tampilkan jendela utama","Pulihkan semua ikon","Keluar (tetap tersembunyi)","Keluar dan pulihkan semua","Gagal membuat jendela utama.","Penyembunyi Ikon Taskbar (menu klik kanan)"],
'ms-MY': [
 "Penyembunyi Ikon Taskbar","Penggunaan:","Buka antara muka grafik","Buka antara muka grafik","Senaraikan semua tetingkap yang boleh dikendalikan","Sembunyikan mengikut PID",
 "Sembunyikan mengikut nama proses (cth. notepad.exe)","Sembunyikan mengikut tajuk tetingkap","Pulihkan mengikut PID","Pulihkan mengikut nama proses","Pulihkan mengikut tajuk tetingkap",
 "Pulihkan semua","Guna dengan --hide: aplikasi kekal di dulang dan memaksa penyembunyian setiap 2 saat","Tunjuk bantuan ini","Contoh:","Argumen tidak dikenali: %s",
 "Tajuk tetingkap","Proses","PID","Status","%d tetingkap","Tiada tetingkap sepadan ditemui.","%d tetingkap disembunyikan.",
 "Gagal mencipta tetingkap residen.","Semua ikon tersembunyi telah dipulihkan.","Ikon tersembunyi untuk PID %lu telah dipulihkan.","Normal","Tersembunyi",
 "%d tetingkap  |  %d tersembunyi  |  Input: PID, nama proses (cth. notepad.exe) atau tajuk tetingkap",
 "PID / nama proses / tajuk tetingkap:","Sembunyikan input","Pulihkan input","Segarkan senarai","Sembunyikan yang dipilih","Pulihkan yang dipilih","Pulihkan semua",
 "Teruskan menyembunyikan (setiap 2 saat)","Petua","Masukkan PID, nama proses, atau tajuk tetingkap.","Tiada tetingkap untuk dipulihkan.",
 "Tunjuk tetingkap utama","Pulihkan semua ikon","Keluar (kekal tersembunyi)","Keluar dan pulihkan semua","Gagal mencipta tetingkap utama.","Penyembunyi Ikon Taskbar (menu klik kanan)"],
'ko-KR': [
 "작업 표시줄 아이콘 숨기기","사용법:","그래픽 인터페이스 열기","그래픽 인터페이스 열기","조작 가능한 모든 창 나열","PID로 숨기기",
 "프로세스 이름으로 숨기기(예: notepad.exe)","창 제목으로 숨기기","PID로 복원","프로세스 이름으로 복원","창 제목으로 복원",
 "모두 복원","--hide와 함께 사용: 앱이 트레이에 상주하며 2초마다 강제로 숨깁니다","이 도움말 표시","예:","알 수 없는 인수: %s",
 "창 제목","프로세스","PID","상태","창 %d개","일치하는 창을 찾을 수 없습니다.","창 %d개를 숨겼습니다.",
 "상주 창을 만들지 못했습니다.","숨겨진 아이콘을 모두 복원했습니다.","PID %lu의 숨겨진 아이콘을 복원했습니다.","보통","숨김",
 "창 %d개  |  숨김 %d개  |  입력: PID, 프로세스 이름(예: notepad.exe) 또는 창 제목",
 "PID / 프로세스 이름 / 창 제목:","입력 숨기기","입력 복원","목록 새로 고침","선택 숨기기","선택 복원","모두 복원",
 "계속 숨기기(2초마다)","팁","PID, 프로세스 이름 또는 창 제목을 입력하세요.","복원할 창을 찾을 수 없습니다.",
 "주 창 표시","모든 아이콘 복원","종료(숨김 유지)","종료하고 모두 복원","주 창을 만들지 못했습니다.","작업 표시줄 아이콘 숨기기(오른쪽 클릭 메뉴)"],
'it-IT': [
 "Nascondi icone della barra delle applicazioni","Utilizzo:","Apri l'interfaccia grafica","Apri l'interfaccia grafica","Elenca tutte le finestre gestibili","Nascondi per PID",
 "Nascondi per nome di processo (es. notepad.exe)","Nascondi per titolo della finestra","Ripristina per PID","Ripristina per nome di processo","Ripristina per titolo della finestra",
 "Ripristina tutto","Usa con --hide: l'app rimane nella barra di sistema e forza la scomparsa ogni 2 secondi","Mostra questa guida","Esempi:","Argomento sconosciuto: %s",
 "Titolo della finestra","Processo","PID","Stato","%d finestra(e)","Nessuna finestra corrispondente trovata.","%d finestra(e) nascosta(e).",
 "Impossibile creare la finestra residente.","Tutte le icone nascoste sono state ripristinate.","Icone nascoste del PID %lu ripristinate.","Normale","Nascosto",
 "%d finestra(e)  |  %d nascoste  |  Input: PID, nome di processo (es. notepad.exe) o titolo della finestra",
 "PID / nome di processo / titolo della finestra:","Nascondi input","Ripristina input","Aggiorna elenco","Nascondi selezionati","Ripristina selezionati","Ripristina tutto",
 "Mantieni nascosto continuamente (ogni 2 s)","Suggerimento","Inserisci un PID, un nome di processo o un titolo di finestra.","Nessuna finestra da ripristinare trovata.",
 "Mostra finestra principale","Ripristina tutte le icone","Esci (mantieni nascosto)","Esci e ripristina tutto","Impossibile creare la finestra principale.","Nascondi icone della barra delle applicazioni (menu contestuale)"],
'nl-NL': [
 "Taakbalk-icoon verbergen","Gebruik:","Grafische interface openen","Grafische interface openen","Alle bedienbare vensters weergeven","Verbergen op PID",
 "Verbergen op procesnaam (bijv. notepad.exe)","Verbergen op venstertitel","Herstellen op PID","Herstellen op procesnaam","Herstellen op venstertitel",
 "Alles herstellen","Gebruik met --hide: de app blijft in het systeemvak en forceert verbergen elke 2 seconden","Deze help weergeven","Voorbeelden:","Onbekend argument: %s",
 "Venstertitel","Proces","PID","Status","%d venster(s)","Geen overeenkomend venster gevonden.","%d venster(s) verborgen.",
 "Kan het verblijfvenster niet maken.","Alle verborgen iconen hersteld.","Verborgen iconen voor PID %lu hersteld.","Normaal","Verborgen",
 "%d venster(s)  |  %d verborgen  |  Invoer: PID, procesnaam (bijv. notepad.exe) of venstertitel",
 "PID / procesnaam / venstertitel:","Invoer verbergen","Invoer herstellen","Lijst vernieuwen","Selectie verbergen","Selectie herstellen","Alles herstellen",
 "Voortdurend verborgen houden (elke 2 s)","Tip","Voer een PID, procesnaam of venstertitel in.","Geen venster gevonden om te herstellen.",
 "Hoofdvenster weergeven","Alle iconen herstellen","Afsluiten (verborgen houden)","Afsluiten en alles herstellen","Kan het hoofdvenster niet maken.","Taakbalk-icoon verbergen (contextmenu)"],
'nl-BE': [
 "Taakbalk-icoon verbergen","Gebruik:","Grafische interface openen","Grafische interface openen","Alle bedienbare vensters weergeven","Verbergen op PID",
 "Verbergen op procesnaam (bijv. notepad.exe)","Verbergen op venstertitel","Herstellen op PID","Herstellen op procesnaam","Herstellen op venstertitel",
 "Alles herstellen","Gebruik met --hide: de app blijft in het systeemvak en forceert verbergen elke 2 seconden","Deze help weergeven","Voorbeelden:","Onbekend argument: %s",
 "Venstertitel","Proces","PID","Status","%d venster(s)","Geen overeenkomend venster gevonden.","%d venster(s) verborgen.",
 "Kan het verblijfvenster niet maken.","Alle verborgen iconen hersteld.","Verborgen iconen voor PID %lu hersteld.","Normaal","Verborgen",
 "%d venster(s)  |  %d verborgen  |  Invoer: PID, procesnaam (bijv. notepad.exe) of venstertitel",
 "PID / procesnaam / venstertitel:","Invoer verbergen","Invoer herstellen","Lijst vernieuwen","Selectie verbergen","Selectie herstellen","Alles herstellen",
 "Voortdurend verborgen houden (elke 2 s)","Tip","Voer een PID, procesnaam of venstertitel in.","Geen venster gevonden om te herstellen.",
 "Hoofdvenster weergeven","Alle iconen herstellen","Afsluiten (verborgen houden)","Afsluiten en alles herstellen","Kan het hoofdvenster niet maken.","Taakbalk-icoon verbergen (contextmenu)"],
'vi-VN': [
 "Công cụ ẩn biểu tượng thanh tác vụ","Cách dùng:","Mở giao diện đồ họa","Mở giao diện đồ họa","Liệt kê tất cả cửa sổ có thể thao tác","Ẩn theo PID",
 "Ẩn theo tên tiến trình (vd: notepad.exe)","Ẩn theo tiêu đề cửa sổ","Khôi phục theo PID","Khôi phục theo tên tiến trình","Khôi phục theo tiêu đề cửa sổ",
 "Khôi phục tất cả","Dùng với --hide: ứng dụng nằm trong khay và ép ẩn mỗi 2 giây","Hiện trợ giúp này","Ví dụ:","Đối số không xác định: %s",
 "Tiêu đề cửa sổ","Tiến trình","PID","Trạng thái","%d cửa sổ","Không tìm thấy cửa sổ phù hợp.","Đã ẩn %d cửa sổ.",
 "Không tạo được cửa sổ thường trú.","Đã khôi phục tất cả biểu tượng bị ẩn.","Đã khôi phục biểu tượng bị ẩn của PID %lu.","Bình thường","Đã ẩn",
 "%d cửa sổ  |  %d đã ẩn  |  Nhập: PID, tên tiến trình (vd: notepad.exe) hoặc tiêu đề cửa sổ",
 "PID / tên tiến trình / tiêu đề cửa sổ:","Ẩn dữ liệu nhập","Khôi phục dữ liệu nhập","Làm mới danh sách","Ẩn mục đã chọn","Khôi phục mục đã chọn","Khôi phục tất cả",
 "Luôn giữ ẩn (mỗi 2 giây)","Mẹo","Vui lòng nhập PID, tên tiến trình hoặc tiêu đề cửa sổ.","Không tìm thấy cửa sổ cần khôi phục.",
 "Hiện cửa sổ chính","Khôi phục tất cả biểu tượng","Thoát (giữ ẩn)","Thoát và khôi phục tất cả","Không tạo được cửa sổ chính.","Công cụ ẩn biểu tượng thanh tác vụ (menu chuột phải)"],
'pl-PL': [
 "Ukrywacz ikon paska zadań","Użycie:","Otwórz interfejs graficzny","Otwórz interfejs graficzny","Wypisz wszystkie obsługiwane okna","Ukryj według PID",
 "Ukryj według nazwy procesu (np. notepad.exe)","Ukryj według tytułu okna","Przywróć według PID","Przywróć według nazwy procesu","Przywróć według tytułu okna",
 "Przywróć wszystkie","Używaj z --hide: aplikacja pozostaje w zasobniku i wymusza ukrywanie co 2 sekundy","Pokaż tę pomoc","Przykłady:","Nieznany argument: %s",
 "Tytuł okna","Proces","PID","Stan","%d okien","Nie znaleziono pasującego okna.","Ukryto %d okien.",
 "Nie udało się utworzyć okna rezydentnego.","Przywrócono wszystkie ukryte ikony.","Przywrócono ukryte ikony dla PID %lu.","Normalny","Ukryty",
 "%d okien  |  %d ukrytych  |  Wejście: PID, nazwa procesu (np. notepad.exe) lub tytuł okna",
 "PID / nazwa procesu / tytuł okna:","Ukryj wpis","Przywróć wpis","Odśwież listę","Ukryj zaznaczone","Przywróć zaznaczone","Przywróć wszystkie",
 "Stale ukrywaj (co 2 s)","Wskazówka","Podaj PID, nazwę procesu lub tytuł okna.","Nie znaleziono okna do przywrócenia.",
 "Pokaż okno główne","Przywróć wszystkie ikony","Zakończ (zostaw ukryte)","Zakończ i przywróć wszystkie","Nie udało się utworzyć okna głównego.","Ukrywacz ikon paska zadań (menu kontekstowe)"],
}


def load_common():
    path = os.path.join(ROOT, 'FileAttrTool', 'locales.json')
    with open(path, encoding='utf-8') as f:
        data = json.load(f)
    return {e['tag']: e for e in data}


def validate():
    tags = list(DATA.keys())
    assert len(tags) == 23, 'need 23 tags, got %d' % len(tags)
    for tag, vals in DATA.items():
        assert len(vals) == len(FIELDS), '%s: %d vals != %d fields' % (tag, len(vals), len(FIELDS))
    # 占位符序列必须与 zh-CN 一致
    def ph(s):
        return re.findall(r'%[-0-9]*[a-zA-Z]', s)
    base = {k: v for k, v in zip(FIELDS, DATA['zh-CN'])}
    for tag, vals in DATA.items():
        for k, v in zip(FIELDS, vals):
            assert ph(v) == ph(base[k]), '%s.%s placeholder mismatch: %r vs %r' % (tag, k, ph(v), ph(base[k]))
    # de-CH 不得出现 ß（瑞士高地德语用 ss）
    for k, v in zip(FIELDS, DATA['de-CH']):
        assert 'ß' not in v, 'de-CH.%s contains ß' % k


def wlit(s):
    """转义为 C++ 宽字符串字面量内容"""
    out = []
    for ch in s:
        o = ord(ch)
        if ch == '\\': out.append('\\\\')
        elif ch == '"': out.append('\\"')
        elif ch == '\n': out.append('\\n')
        elif 0x20 <= o < 0x7f: out.append(ch)
        else: out.append('\\u%04x' % o)
    return ''.join(out)


def rc_str(s):
    return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'


def build_locales():
    common = load_common()
    result = []
    for tag, vals in DATA.items():
        c = common[tag]
        e = {k: c[k] for k in COMMON}
        for k, v in zip(FIELDS, vals):
            e[k] = v
        # 应用专属：菜单/关于文案修正
        e['menu_about'] = {
            'zh-CN':'关于任务栏图标收纳工具','zh-TW':'關於工作列圖示收納工具',
            'en-US':'About Taskbar Icon Hider','en-GB':'About Taskbar Icon Hider',
            'es-ES':'Acerca de Ocultador de iconos','es-419':'Acerca de Ocultador de iconos',
            'pt-PT':'Acerca do Ocultador de ícones','pt-BR':'Sobre o Ocultador de ícones',
            'fr-FR':"À propos du masqueur d'icônes",'fr-CA':"À propos du masqueur d'icônes",
            'de-DE':'Über Taskbar-Symbol-Leisten-Verstecker','de-CH':'Über Taskbar-Symbol-Leisten-Verstecker',
            'ja-JP':'タスクバーアイコン非表示ツールについて','ru-RU':'О программе «Скрытие значков панели задач»',
            'ar-SA':'حول أداة إخفاء أيقونات شريط المهام','id-ID':'Tentang Penyembunyi Ikon Taskbar',
            'ms-MY':'Perihal Penyembunyi Ikon Taskbar','ko-KR':'작업 표시줄 아이콘 숨기기 정보',
            'it-IT':'Informazioni su Nascondi icone','nl-NL':'Over Taakbalk-icoon verbergen',
            'nl-BE':'Over Taakbalk-icoon verbergen','vi-VN':'Giới thiệu về Công cụ ẩn biểu tượng',
            'pl-PL':'O Ukrywaczu ikon paska zadań',
        }[tag]
        e['a_desc'] = {
            'zh-CN':'轻量 Windows 工具，用于隐藏/恢复其它程序的任务栏图标。',
            'zh-TW':'輕量 Windows 工具，用於隱藏/還原其它程式的工作列圖示。',
            'en-US':'A lightweight Windows tool to hide and restore taskbar icons of other programs.',
            'en-GB':'A lightweight Windows utility to hide and restore taskbar icons of other programs.',
            'es-ES':'Una herramienta ligera de Windows para ocultar y restaurar los iconos de la barra de tareas de otros programas.',
            'es-419':'Una herramienta ligera de Windows para ocultar y restaurar los iconos de la barra de tareas de otros programas.',
            'pt-PT':'Uma ferramenta Windows leve para ocultar e restaurar os ícones da barra de tarefas de outros programas.',
            'pt-BR':'Um aplicativo Windows leve para ocultar e restaurar os ícones da barra de tarefas de outros programas.',
            'fr-FR':"Un outil Windows léger pour masquer et restaurer les icônes de la barre des tâches d'autres programmes.",
            'fr-CA':"Un outil Windows léger pour masquer et restaurer les icônes de la barre des tâches d'autres programmes.",
            'de-DE':'Ein schlankes Windows-Werkzeug zum Verstecken und Wiederherstellen von Taskbar-Symbolen anderer Programme.',
            'de-CH':'Ein schlankes Windows-Werkzeug zum Verstecken und Wiederherstellen von Taskbar-Symbolen anderer Programme.',
            'ja-JP':'他のプログラムのタスクバーアイコンを非表示・復元する軽量 Windows ツールです。',
            'ru-RU':'Лёгкая утилита Windows для скрытия и восстановления значков панели задач других программ.',
            'ar-SA':'أداة Windows خفيفة لإخفاء واستعادة أيقونات شريط المهام للبرامج الأخرى.',
            'id-ID':'Alat Windows ringan untuk menyembunyikan dan memulihkan ikon taskbar program lain.',
            'ms-MY':'Alat Windows ringan untuk menyembunyikan dan memulihkan ikon taskbar program lain.',
            'ko-KR':'다른 프로그램의 작업 표시줄 아이콘을 숨기고 복원하는 가벼운 Windows 도구입니다.',
            'it-IT':'Un leggero strumento Windows per nascondere e ripristinare le icone della barra delle applicazioni di altri programmi.',
            'nl-NL':'Een lichte Windows-tool om taakbalk-iconen van andere programma\'s te verbergen en herstellen.',
            'nl-BE':'Een lichte Windows-tool om taakbalk-iconen van andere programma\'s te verbergen en herstellen.',
            'vi-VN':'Công cụ Windows nhẹ để ẩn và khôi phục biểu tượng thanh tác vụ của các chương trình khác.',
            'pl-PL':'Lekkie narzędzie Windows do ukrywania i przywracania ikon paska zadań innych programów.',
        }[tag]
        result.append(e)
    return result


def gen_header(locales):
    lines = ['#pragma once', '// Auto-generated by gen_sources.py - do not edit',
             '#include <windows.h>', '', 'struct LocaleInfo {',
             '    LPCWSTR tag, name, font;', '    WORD lcid;', '    BOOL rtl;',
             '    LPCWSTR menu_lang, menu_auto, menu_about, a_author, a_repo, a_ok, a_desc, title;',
             '    LPCWSTR ' + ', '.join(FIELDS) + ';', '};', '',
             'static const LocaleInfo g_locales[] = {']
    for e in locales:
        parts = [
            'L"%s"' % e['tag'], 'L"%s"' % wlit(e['name']), 'L"%s"' % e['font'],
            '0x%s' % e['lcid'], 'TRUE' if e['rtl'] else 'FALSE',
        ]
        common_strs = ['menu_lang','menu_auto','menu_about','a_author','a_repo','a_ok','a_desc','title']
        for k in common_strs:
            v = e[k] if k != 'title' else e['app_name']
            parts.append('L"%s"' % wlit(v))
        for k in FIELDS:
            parts.append('L"%s"' % wlit(e[k]))
        lines.append('    { ' + ', '.join(parts) + ' },')
    lines.append('};')
    lines.append('static const int g_localeCount = %d;' % len(locales))
    return '\n'.join(lines) + '\n'


def gen_rc(locales):
    lines = ['#include <windows.h>', '', 'VS_VERSION_INFO VERSIONINFO',
             ' FILEVERSION 2,0,0,0', ' PRODUCTVERSION 2,0,0,0',
             ' FILEFLAGSMASK 0x3fL', ' FILEFLAGS 0x0L', ' FILEOS 0x40004L',
             ' FILETYPE 0x1L', ' FILESUBTYPE 0x0L', 'BEGIN',
             '  BLOCK "StringFileInfo"', '  BEGIN']
    seen = set()
    for e in locales:
        key = e['lcid']
        if key in seen: continue
        seen.add(key)
        desc = e['app_name'] + ' v2.0.0'
        lines.append('    BLOCK "%s04b0"' % key)
        lines.append('    BEGIN')
        lines.append('      VALUE "CompanyName", ' + rc_str(AUTHOR))
        lines.append('      VALUE "FileDescription", ' + rc_str(desc))
        lines.append('      VALUE "FileVersion", ' + rc_str(VERSION_STR))
        lines.append('      VALUE "InternalName", "TaskbarIconHider"')
        lines.append('      VALUE "LegalCopyright", ' + rc_str('Copyright (C) ' + AUTHOR))
        lines.append('      VALUE "OriginalFilename", "TaskbarIconHider.exe"')
        lines.append('      VALUE "ProductName", ' + rc_str(APP))
        lines.append('      VALUE "ProductVersion", ' + rc_str(VERSION_STR))
        lines.append('      VALUE "Author", ' + rc_str(AUTHOR))
        lines.append('      VALUE "Comments", ' + rc_str(REPO))
        lines.append('      VALUE "PrivateBuild", ' + rc_str(REPO))
        lines.append('    END')
    lines += ['  END', '  BLOCK "VarFileInfo"', '  BEGIN']
    trans = []
    seen_t = set()
    for e in locales:
        lc = e['lcid']
        if lc in seen_t: continue
        seen_t.add(lc)
        trans.append('0x%s, 1200' % lc)
    lines.append('    VALUE "Translation", ' + ', '.join(trans))
    lines += ['  END', 'END', '']
    return '\n'.join(lines)


def main():
    validate()
    locales = build_locales()
    with open(os.path.join(HERE, 'locales.json'), 'w', encoding='utf-8') as f:
        json.dump(locales, f, ensure_ascii=False, indent=2)
    with open(os.path.join(HERE, 'Locales.h'), 'w', encoding='utf-8') as f:
        f.write(gen_header(locales))
    with open(os.path.join(HERE, 'taskbar_version.rc'), 'w', encoding='utf-8') as f:
        f.write(gen_rc(locales))
    print('OK: %d locales x %d fields' % (len(locales), len(FIELDS)))
    print('  Locales.h, locales.json, taskbar_version.rc generated')


if __name__ == '__main__':
    main()
