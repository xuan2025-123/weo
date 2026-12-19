#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
FileAttrTool 多语言资源生成器
=============================
从本文件内的翻译表产出 locales.json 与 locales.py。
语言标签共 23 个（标准 BCP 47），元数据（lcid/name/rtl/font/菜单/关于通用字段）
复用 calculator/locales.json 与 AutoPacker_cpp/locales.json，保证三个项目一致。

校验：
  * 每种语言字段数一致
  * 占位符 %d/%s 序列与 zh-CN 基准一致
  * de-CH 不得出现 ß（统一替换为 ss）
"""
import json
import os
import re
import pprint

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)

AUTHOR = 'Xuanhhx'
REPO_URL = 'https://github.com/xuanhhx/fileattrtool'

APP_KEYS = [
    'title', 'menu_about',
    'btn_add_file', 'btn_add_folder', 'btn_remove', 'btn_clear',
    'chk_recursive', 'btn_hidden', 'btn_hidden_sys', 'btn_normal', 'btn_refresh',
    'status_ready', 'log_started', 'log_tip',
    'filter_all', 'dlg_open_title', 'dlg_folder_title',
    'msg_no_select', 'msg_clear_confirm', 'msg_empty', 'msg_busy',
    'log_drag_added', 'log_browse_added', 'log_dup', 'log_folder_added',
    'log_removed', 'log_cleared', 'log_processing',
    'log_ok', 'log_ok_sub', 'log_fail',
    'log_done', 'log_done_sub', 'status_done', 'status_done_ok',
    'log_status_header', 'log_status_footer', 'log_unreadable',
    'flag_hidden', 'flag_system', 'flag_dir', 'flag_normal',
    'log_refreshed', 'status_items', 'status_list', 'status_cleared',
    'log_empty', 'err_unknown',
    'attr_hidden', 'attr_hidden_sys', 'attr_normal',
    'a_desc',
]


def row(*values):
    assert len(values) == len(APP_KEYS), (len(values), len(APP_KEYS))
    return dict(zip(APP_KEYS, values))


DATA = {}

DATA['zh-CN'] = row(
    '文件属性设置工具', '关于文件属性设置工具',
    '+ 添加文件', '+ 添加文件夹', '- 移除选中', 'x 清空列表',
    '递归处理子文件夹中的内容', '设为隐藏', '设为隐藏+系统文件',
    '恢复正常属性', '刷新状态',
    '就绪 - 请添加文件或文件夹',
    '文件属性设置工具已启动。',
    '提示: 可以拖拽文件/文件夹到窗口，或点击「添加文件/文件夹」按钮。',
    '所有文件', '选择文件（可多选）', '选择文件夹',
    '请先在列表中选中要移除的项目。', '确定要清空整个列表吗？',
    '列表为空，请先添加文件或文件夹。', '正在处理中，请稍候...',
    '拖拽添加了 %d 个项目。', '通过浏览添加了 %d 个文件。',
    '所选文件已在列表中（已去重）。', '添加文件夹: %s', '移除: %s',
    '已清空列表（移除了 %d 个项目）。', '正在处理: %s',
    '[OK] [%s] %s', '[OK] [%s] %s (含 %d 个子项目)', '[FAIL] [%s] %s - %s',
    '完成: %d 成功, %d 失败', '完成: %d 成功, %d 失败 (递归处理了 %d 个子项目)',
    '完成: %d 成功, %d 失败', '完成: %d 个项目已设置为[%s]',
    '=== 当前属性状态 ===', '====================', '%s -> [无法读取]',
    '隐藏', '系统', '目录', '正常',
    '已刷新 %d 个项目的属性状态', '已添加 %d 个项目',
    '当前列表有 %d 个项目', '列表已清空', '列表为空。', '未知错误',
    '隐藏', '隐藏+系统', '正常',
    '轻量 Windows 工具，用于批量设置文件/文件夹的隐藏与系统属性。',
)

DATA['zh-TW'] = row(
    '檔案屬性設定工具', '關於檔案屬性設定工具',
    '+ 新增檔案', '+ 新增資料夾', '- 移除選取', 'x 清空清單',
    '遞迴處理子資料夾中的內容', '設為隱藏', '設為隱藏+系統檔案',
    '還原正常屬性', '重新整理狀態',
    '就緒 - 請新增檔案或資料夾',
    '檔案屬性設定工具已啟動。',
    '提示：可以拖曳檔案/資料夾到視窗，或點選「新增檔案/新增資料夾」按鈕。',
    '所有檔案', '選擇檔案（可複選）', '選擇資料夾',
    '請先在清單中選取要移除的項目。', '確定要清空整個清單嗎？',
    '清單為空，請先新增檔案或資料夾。', '正在處理中，請稍候...',
    '拖曳新增了 %d 個項目。', '透過瀏覽新增了 %d 個檔案。',
    '所選檔案已在清單中（已去重）。', '新增資料夾: %s', '移除: %s',
    '已清空清單（移除了 %d 個項目）。', '正在處理: %s',
    '[OK] [%s] %s', '[OK] [%s] %s (含 %d 個子項目)', '[FAIL] [%s] %s - %s',
    '完成: %d 成功, %d 失敗', '完成: %d 成功, %d 失敗 (遞迴處理了 %d 個子項目)',
    '完成: %d 成功, %d 失敗', '完成: %d 個項目已設定為[%s]',
    '=== 目前屬性狀態 ===', '====================', '%s -> [無法讀取]',
    '隱藏', '系統', '目錄', '正常',
    '已重新整理 %d 個項目的屬性狀態', '已新增 %d 個項目',
    '目前清單有 %d 個項目', '清單已清空', '清單為空。', '未知錯誤',
    '隱藏', '隱藏+系統', '正常',
    '輕量 Windows 工具，用於批次設定檔案/資料夾的隱藏與系統屬性。',
)

DATA['en-US'] = row(
    'File Attribute Tool', 'About File Attribute Tool',
    '+ Add files', '+ Add folder', '- Remove selected', 'x Clear list',
    'Process subfolders recursively', 'Set hidden', 'Set hidden + system',
    'Restore normal', 'Refresh status',
    'Ready - add files or folders',
    'File Attribute Tool started.',
    'Tip: drag files/folders onto the window, or click the Add files/Add folder buttons.',
    'All files', 'Select files (multiple)', 'Select folder',
    'Select the items to remove first.', 'Clear the whole list?',
    'The list is empty. Add files or folders first.', 'Processing, please wait...',
    'Added %d items by drag and drop.', 'Added %d files via browse.',
    'The selected files are already in the list (duplicates skipped).',
    'Added folder: %s', 'Removed: %s', 'List cleared (%d items removed).',
    'Processing: %s',
    '[OK] [%s] %s', '[OK] [%s] %s (%d sub-items)', '[FAIL] [%s] %s - %s',
    'Done: %d succeeded, %d failed',
    'Done: %d succeeded, %d failed (%d sub-items processed)',
    'Done: %d succeeded, %d failed', 'Done: %d items set to [%s]',
    '=== Current attributes ===', '====================', '%s -> [unreadable]',
    'Hidden', 'System', 'Directory', 'Normal',
    'Refreshed the status of %d items', 'Added %d items',
    'The list has %d items', 'List cleared', 'The list is empty.',
    'Unknown error',
    'Hidden', 'Hidden+System', 'Normal',
    'A lightweight Windows tool for setting hidden and system attributes on files and folders.',
)

DATA['en-GB'] = dict(DATA['en-US'])
DATA['en-GB'].update({
    'title': 'File Attribute Tool',
    'tip': None,
})
DATA['en-GB'].pop('tip', None)
DATA['en-GB'].update({
    'menu_about': 'About File Attribute Tool',
    'log_tip': 'Tip: drag files/folders onto the window, or click the Add files/Add folder buttons.',
    'status_ready': 'Ready - add files or folders',
    'dlg_open_title': 'Select files (multiple)',
    'a_desc': 'A lightweight Windows utility for setting hidden and system attributes on files and folders.',
})

DATA['es-ES'] = row(
    'Herramienta de atributos de archivos', 'Acerca de Herramienta de atributos de archivos',
    '+ Añadir archivos', '+ Añadir carpeta', '- Quitar seleccionados', 'x Vaciar lista',
    'Procesar subcarpetas recursivamente', 'Establecer oculto', 'Establecer oculto + sistema',
    'Restaurar normal', 'Actualizar estado',
    'Listo: añada archivos o carpetas',
    'Herramienta de atributos de archivos iniciada.',
    'Consejo: arrastre archivos/carpetas a la ventana o haga clic en Añadir archivos/Añadir carpeta.',
    'Todos los archivos', 'Seleccionar archivos (varios)', 'Seleccionar carpeta',
    'Seleccione primero los elementos que desea quitar.', '¿Vaciar toda la lista?',
    'La lista está vacía. Añada archivos o carpetas primero.', 'Procesando, espere...',
    'Se añadieron %d elementos arrastrando.', 'Se añadieron %d archivos mediante el explorador.',
    'Los archivos seleccionados ya están en la lista (duplicados ignorados).',
    'Carpeta añadida: %s', 'Quitado: %s', 'Lista vaciada (se quitaron %d elementos).',
    'Procesando: %s',
    '[OK] [%s] %s', '[OK] [%s] %s (%d subelementos)', '[FAIL] [%s] %s - %s',
    'Hecho: %d correctos, %d fallidos',
    'Hecho: %d correctos, %d fallidos (%d subelementos procesados)',
    'Hecho: %d correctos, %d fallidos', 'Hecho: %d elementos establecidos a [%s]',
    '=== Estado actual de atributos ===', '====================', '%s -> [ilegible]',
    'Oculto', 'Sistema', 'Directorio', 'Normal',
    'Estado actualizado de %d elementos', 'Se añadieron %d elementos',
    'La lista tiene %d elementos', 'Lista vaciada', 'La lista está vacía.',
    'Error desconocido',
    'Oculto', 'Oculto+Sistema', 'Normal',
    'Una herramienta ligera de Windows para establecer atributos ocultos y de sistema en archivos y carpetas.',
)

DATA['es-419'] = dict(DATA['es-ES'])
DATA['es-419'].update({
    'btn_add_file': '+ Agregar archivos',
    'btn_add_folder': '+ Agregar carpeta',
    'status_ready': 'Listo: agregue archivos o carpetas',
    'log_started': 'Herramienta de atributos de archivos iniciada.',
    'log_tip': 'Consejo: arrastre archivos o carpetas a la ventana o haga clic en los botones Agregar archivos/Agregar carpeta.',
    'log_drag_added': 'Se agregaron %d elementos arrastrando.',
    'log_browse_added': 'Se agregaron %d archivos mediante el explorador.',
    'log_dup': 'Los archivos seleccionados ya están en la lista (se ignoraron duplicados).',
    'log_folder_added': 'Carpeta agregada: %s',
    'msg_empty': 'La lista está vacía. Agregue archivos o carpetas primero.',
    'a_desc': 'Una herramienta ligera de Windows para establecer atributos ocultos y de sistema en archivos y carpetas.',
})

DATA['pt-PT'] = row(
    'Ferramenta de Atributos de Ficheiros', 'Acerca da Ferramenta de Atributos de Ficheiros',
    '+ Adicionar ficheiros', '+ Adicionar pasta', '- Remover selecionados', 'x Limpar lista',
    'Processar subpastas recursivamente', 'Definir oculto', 'Definir oculto + sistema',
    'Restaurar normal', 'Atualizar estado',
    'Pronto — adicione ficheiros ou pastas',
    'Ferramenta de Atributos de Ficheiros iniciada.',
    'Dica: arraste ficheiros/pastas para a janela ou clique em Adicionar ficheiros/Adicionar pasta.',
    'Todos os ficheiros', 'Selecionar ficheiros (vários)', 'Selecionar pasta',
    'Selecione primeiro os itens a remover.', 'Limpar toda a lista?',
    'A lista está vazia. Adicione ficheiros ou pastas primeiro.', 'A processar, aguarde...',
    'Adicionados %d itens por arrastamento.', 'Adicionados %d ficheiros por navegação.',
    'Os ficheiros selecionados já estão na lista (sem duplicados).',
    'Pasta adicionada: %s', 'Removido: %s', 'Lista limpa (%d itens removidos).',
    'A processar: %s',
    '[OK] [%s] %s', '[OK] [%s] %s (%d subitens)', '[FALHA] [%s] %s - %s',
    'Concluído: %d com êxito, %d falhados',
    'Concluído: %d com êxito, %d falhados (%d subitens processados)',
    'Concluído: %d com êxito, %d falhados',
    'Concluído: %d itens definidos como [%s]',
    '=== Estado atual dos atributos ===', '====================', '%s -> [ilegível]',
    'Oculto', 'Sistema', 'Diretório', 'Normal',
    'Estado atualizado de %d itens', 'Adicionados %d itens',
    'A lista tem %d itens', 'Lista limpa', 'A lista está vazia.',
    'Erro desconhecido',
    'Oculto', 'Oculto+Sistema', 'Normal',
    'Uma ferramenta Windows leve para definir atributos ocultos e de sistema em ficheiros e pastas.',
)

DATA['pt-BR'] = row(
    'Ferramenta de Atributos de Arquivos', 'Sobre a Ferramenta de Atributos de Arquivos',
    '+ Adicionar arquivos', '+ Adicionar pasta', '- Remover selecionados', 'x Limpar lista',
    'Processar subpastas recursivamente', 'Definir oculto', 'Definir oculto + sistema',
    'Restaurar normal', 'Atualizar status',
    'Pronto — adicione arquivos ou pastas',
    'Ferramenta de Atributos de Arquivos iniciada.',
    'Dica: arraste arquivos/pastas para a janela ou clique em Adicionar arquivos/Adicionar pasta.',
    'Todos os arquivos', 'Selecionar arquivos (vários)', 'Selecionar pasta',
    'Selecione primeiro os itens a remover.', 'Limpar toda a lista?',
    'A lista está vazia. Adicione arquivos ou pastas primeiro.', 'Processando, aguarde...',
    'Adicionados %d itens por arrastar.', 'Adicionados %d arquivos pela seleção.',
    'Os arquivos selecionados já estão na lista (sem duplicatas).',
    'Pasta adicionada: %s', 'Removido: %s', 'Lista limpa (%d itens removidos).',
    'Processando: %s',
    '[OK] [%s] %s', '[OK] [%s] %s (%d subitens)', '[FALHA] [%s] %s - %s',
    'Concluído: %d com sucesso, %d falharam',
    'Concluído: %d com sucesso, %d falharam (%d subitens processados)',
    'Concluído: %d com sucesso, %d falharam',
    'Concluído: %d itens definidos como [%s]',
    '=== Status atual dos atributos ===', '====================', '%s -> [ilegível]',
    'Oculto', 'Sistema', 'Diretório', 'Normal',
    'Status atualizado de %d itens', 'Adicionados %d itens',
    'A lista tem %d itens', 'Lista limpa', 'A lista está vazia.',
    'Erro desconhecido',
    'Oculto', 'Oculto+Sistema', 'Normal',
    'Uma ferramenta Windows leve para definir atributos ocultos e de sistema em arquivos e pastas.',
)

DATA['fr-FR'] = row(
    'Outil des attributs de fichiers', "À propos de l'outil des attributs de fichiers",
    '+ Ajouter des fichiers', '+ Ajouter un dossier', '- Supprimer la sélection', 'x Vider la liste',
    'Traiter les sous-dossiers de façon récursive', 'Définir masqué', 'Définir masqué + système',
    'Restaurer normal', 'Actualiser l\'état',
    'Prêt — ajoutez des fichiers ou dossiers',
    'Outil des attributs de fichiers démarré.',
    'Astuce : glissez des fichiers/dossiers sur la fenêtre ou cliquez sur Ajouter des fichiers/Ajouter un dossier.',
    'Tous les fichiers', 'Sélectionner des fichiers (multiple)', 'Sélectionner un dossier',
    'Sélectionnez d\'abord les éléments à supprimer.', 'Vider toute la liste ?',
    'La liste est vide. Ajoutez d\'abord des fichiers ou dossiers.',
    'Traitement en cours, veuillez patienter...',
    '%d éléments ajoutés par glisser-déposer.', '%d fichiers ajoutés via la navigation.',
    'Les fichiers sélectionnés sont déjà dans la liste (doublons ignorés).',
    'Dossier ajouté : %s', 'Supprimé : %s', 'Liste vidée (%d éléments supprimés).',
    'Traitement : %s',
    '[OK] [%s] %s', '[OK] [%s] %s (%d sous-éléments)', '[ÉCHEC] [%s] %s - %s',
    'Terminé : %d réussis, %d échoués',
    'Terminé : %d réussis, %d échoués (%d sous-éléments traités)',
    'Terminé : %d réussis, %d échoués', 'Terminé : %d éléments définis sur [%s]',
    '=== État actuel des attributs ===', '====================', '%s -> [illisible]',
    'Masqué', 'Système', 'Dossier', 'Normal',
    'État actualisé pour %d éléments', '%d éléments ajoutés',
    'La liste contient %d éléments', 'Liste vidée', 'La liste est vide.',
    'Erreur inconnue',
    'Masqué', 'Masqué+Système', 'Normal',
    'Un outil Windows léger pour définir les attributs masqué et système des fichiers et dossiers.',
)

DATA['fr-CA'] = dict(DATA['fr-FR'])
DATA['fr-CA'].update({
    'menu_about': "À propos de l'outil des attributs de fichiers",
    'log_tip': 'Astuce : glissez les fichiers/dossiers dans la fenêtre ou cliquez sur les boutons Ajouter des fichiers/Ajouter un dossier.',
    'dlg_folder_title': 'Sélectionner un dossier',
    'a_desc': 'Un outil Windows léger pour définir les attributs masqué et système des fichiers et des dossiers.',
})

DATA['de-DE'] = row(
    'Dateiattribut-Werkzeug', 'Über Dateiattribut-Werkzeug',
    '+ Dateien hinzufügen', '+ Ordner hinzufügen', '- Auswahl entfernen', 'x Liste leeren',
    'Unterordner rekursiv verarbeiten', 'Versteckt setzen', 'Versteckt + System setzen',
    'Normal wiederherstellen', 'Status aktualisieren',
    'Bereit - Dateien oder Ordner hinzufügen',
    'Dateiattribut-Werkzeug gestartet.',
    'Tipp: Dateien/Ordner in das Fenster ziehen oder auf „Dateien hinzufügen“/„Ordner hinzufügen“ klicken.',
    'Alle Dateien', 'Dateien auswählen (mehrfach)', 'Ordner auswählen',
    'Zuerst die zu entfernenden Elemente auswählen.', 'Die gesamte Liste leeren?',
    'Die Liste ist leer. Zuerst Dateien oder Ordner hinzufügen.',
    'Verarbeitung läuft, bitte warten...',
    '%d Elemente per Drag & Drop hinzugefügt.', '%d Dateien über die Dateiauswahl hinzugefügt.',
    'Die ausgewählten Dateien sind bereits in der Liste (Duplikate ignoriert).',
    'Ordner hinzugefügt: %s', 'Entfernt: %s', 'Liste geleert (%d Elemente entfernt).',
    'Verarbeite: %s',
    '[OK] [%s] %s', '[OK] [%s] %s (%d Unterelemente)', '[FEHLER] [%s] %s - %s',
    'Fertig: %d erfolgreich, %d fehlgeschlagen',
    'Fertig: %d erfolgreich, %d fehlgeschlagen (%d Unterelemente verarbeitet)',
    'Fertig: %d erfolgreich, %d fehlgeschlagen', 'Fertig: %d Elemente auf [%s] gesetzt',
    '=== Aktueller Attributstatus ===', '====================', '%s -> [nicht lesbar]',
    'Versteckt', 'System', 'Verzeichnis', 'Normal',
    'Status von %d Elementen aktualisiert', '%d Elemente hinzugefügt',
    'Die Liste enthält %d Elemente', 'Liste geleert', 'Die Liste ist leer.',
    'Unbekannter Fehler',
    'Versteckt', 'Versteckt+System', 'Normal',
    'Ein schlankes Windows-Werkzeug zum Setzen von Versteckt- und Systemattributen für Dateien und Ordner.',
)

# de-CH: 瑞士高地德语统一用 ss 代替 ß
DATA['de-CH'] = {k: (v.replace('ß', 'ss') if isinstance(v, str) else v)
                  for k, v in DATA['de-DE'].items()}

DATA['ja-JP'] = row(
    'ファイル属性設定ツール', 'ファイル属性設定ツールについて',
    '+ ファイルを追加', '+ フォルダーを追加', '- 選択を削除', 'x リストをクリア',
    'サブフォルダーを再帰的に処理', '隠し属性に設定', '隠し+システム属性に設定',
    '通常属性に戻す', '状態を更新',
    '準備完了 — ファイルまたはフォルダーを追加してください',
    'ファイル属性設定ツールを起動しました。',
    'ヒント: ファイル/フォルダーをウィンドウにドラッグするか、「ファイルを追加」「フォルダーを追加」ボタンをクリックしてください。',
    'すべてのファイル', 'ファイルを選択（複数可）', 'フォルダーを選択',
    'まず削除する項目を選択してください。', 'リスト全体をクリアしますか？',
    'リストが空です。先にファイルまたはフォルダーを追加してください。',
    '処理中です。しばらくお待ちください...',
    'ドラッグで %d 件追加しました。', '参照で %d 件のファイルを追加しました。',
    '選択したファイルはすでにリストにあります（重複排除）。',
    'フォルダーを追加: %s', '削除: %s', 'リストをクリアしました（%d 件を削除）。',
    '処理中: %s',
    '[OK] [%s] %s', '[OK] [%s] %s (サブ項目 %d 件)', '[失敗] [%s] %s - %s',
    '完了: 成功 %d 件、失敗 %d 件',
    '完了: 成功 %d 件、失敗 %d 件 (サブ項目 %d 件を処理)',
    '完了: 成功 %d 件、失敗 %d 件', '完了: %d 件を [%s] に設定しました',
    '=== 現在の属性状態 ===', '====================', '%s -> [読み取り不可]',
    '隠し', 'システム', 'フォルダー', '通常',
    '%d 件の属性状態を更新しました', '%d 件追加しました',
    'リストに %d 件あります', 'リストをクリアしました', 'リストが空です。',
    '不明なエラー',
    '隠し', '隠し+システム', '通常',
    'ファイルやフォルダーの隠し属性・システム属性を一括設定する軽量 Windows ツールです。',
)

DATA['ru-RU'] = row(
    'Утилита атрибутов файлов', 'О программе «Утилита атрибутов файлов»',
    '+ Добавить файлы', '+ Добавить папку', '- Удалить выбранные', 'x Очистить список',
    'Обрабатывать вложенные папки рекурсивно', 'Установить скрытый',
    'Установить скрытый + системный', 'Восстановить обычный', 'Обновить состояние',
    'Готово - добавьте файлы или папки',
    'Утилита атрибутов файлов запущена.',
    'Подсказка: перетащите файлы/папки в окно или нажмите кнопки «Добавить файлы»/«Добавить папку».',
    'Все файлы', 'Выбрать файлы (несколько)', 'Выбрать папку',
    'Сначала выберите элементы для удаления.', 'Очистить весь список?',
    'Список пуст. Сначала добавьте файлы или папки.', 'Обработка, пожалуйста, подождите...',
    'Добавлено элементов перетаскиванием: %d.', 'Добавлено файлов через диалог: %d.',
    'Выбранные файлы уже есть в списке (дубликаты пропущены).',
    'Добавлена папка: %s', 'Удалено: %s', 'Список очищен (удалено элементов: %d).',
    'Обработка: %s',
    '[OK] [%s] %s', '[OK] [%s] %s (вложенных элементов: %d)', '[ОШИБКА] [%s] %s - %s',
    'Готово: успешно %d, ошибок %d',
    'Готово: успешно %d, ошибок %d (обработано вложенных: %d)',
    'Готово: успешно %d, ошибок %d', 'Готово: %d элементов установлено в [%s]',
    '=== Текущие атрибуты ===', '====================', '%s -> [не удалось прочитать]',
    'Скрытый', 'Системный', 'Папка', 'Обычный',
    'Обновлено состояние элементов: %d', 'Добавлено элементов: %d',
    'В списке элементов: %d', 'Список очищен', 'Список пуст.',
    'Неизвестная ошибка',
    'Скрытый', 'Скрытый+Системный', 'Обычный',
    'Лёгкая утилита Windows для массовой установки скрытых и системных атрибутов файлов и папок.',
)

DATA['ar-SA'] = row(
    'أداة خصائص الملفات', 'حول أداة خصائص الملفات',
    '+ إضافة ملفات', '+ إضافة مجلد', '- إزالة المحدد', 'x مسح القائمة',
    'معالجة المجلدات الفرعية بشكل متكرر', 'تعيين مخفي', 'تعيين مخفي + نظام',
    'استعادة عادي', 'تحديث الحالة',
    'جاهز — أضف ملفات أو مجلدات',
    'تم تشغيل أداة خصائص الملفات.',
    'تلميح: اسحب الملفات/المجلدات إلى النافذة أو انقر على زري «إضافة ملفات»/«إضافة مجلد».',
    'كل الملفات', 'اختر ملفات (متعددة)', 'اختر مجلدًا',
    'اختر العناصر المراد إزالتها أولًا.', 'مسح القائمة بالكامل؟',
    'القائمة فارغة. أضف ملفات أو مجلدات أولًا.', 'جارٍ المعالجة، يرجى الانتظار...',
    'تمت إضافة %d عنصرًا بالسحب.', 'تمت إضافة %d ملفًا عبر الاستعراض.',
    'الملفات المحددة موجودة بالفعل في القائمة (تم تجاهل التكرار).',
    'تمت إضافة المجلد: %s', 'تمت الإزالة: %s', 'تم مسح القائمة (أُزيل %d عنصرًا).',
    'جارٍ المعالجة: %s',
    '[OK] [%s] %s', '[OK] [%s] %s (%d عنصرًا فرعيًا)', '[فشل] [%s] %s - %s',
    'اكتمل: %d نجح، %d فشل',
    'اكتمل: %d نجح، %d فشل (تمت معالجة %d عنصرًا فرعيًا)',
    'اكتمل: %d نجح، %d فشل', 'اكتمل: تم تعيين %d عنصرًا على [%s]',
    '=== الخصائص الحالية ===', '====================', '%s -> [تعذرت القراءة]',
    'مخفي', 'نظام', 'مجلد', 'عادي',
    'تم تحديث خصائص %d عنصرًا', 'تمت إضافة %d عنصرًا',
    'القائمة تحتوي على %d عنصرًا', 'تم مسح القائمة', 'القائمة فارغة.',
    'خطأ غير معروف',
    'مخفي', 'مخفي+نظام', 'عادي',
    'أداة Windows خفيفة لتعيين خصائص الإخفاء والنظام على الملفات والمجلدات دفعة واحدة.',
)

DATA['id-ID'] = row(
    'Alat Atribut Berkas', 'Tentang Alat Atribut Berkas',
    '+ Tambah berkas', '+ Tambah folder', '- Hapus yang dipilih', 'x Kosongkan daftar',
    'Proses subfolder secara rekursif', 'Atur tersembunyi', 'Atur tersembunyi + sistem',
    'Pulihkan normal', 'Segarkan status',
    'Siap — tambahkan berkas atau folder',
    'Alat Atribut Berkas telah dimulai.',
    'Tips: seret berkas/folder ke jendela, atau klik tombol Tambah berkas/Tambah folder.',
    'Semua berkas', 'Pilih berkas (beberapa)', 'Pilih folder',
    'Pilih dulu item yang akan dihapus.', 'Kosongkan seluruh daftar?',
    'Daftar kosong. Tambahkan berkas atau folder dulu.', 'Memproses, harap tunggu...',
    'Menambahkan %d item dengan seret.', 'Menambahkan %d berkas melalui dialog.',
    'Berkas yang dipilih sudah ada di daftar (duplikat diabaikan).',
    'Folder ditambahkan: %s', 'Dihapus: %s', 'Daftar dikosongkan (%d item dihapus).',
    'Memproses: %s',
    '[OK] [%s] %s', '[OK] [%s] %s (%d subitem)', '[GAGAL] [%s] %s - %s',
    'Selesai: %d berhasil, %d gagal',
    'Selesai: %d berhasil, %d gagal (%d subitem diproses)',
    'Selesai: %d berhasil, %d gagal', 'Selesai: %d item diatur ke [%s]',
    '=== Status atribut saat ini ===', '====================', '%s -> [tidak dapat dibaca]',
    'Tersembunyi', 'Sistem', 'Folder', 'Normal',
    'Status %d item disegarkan', '%d item ditambahkan',
    'Daftar berisi %d item', 'Daftar dikosongkan', 'Daftar kosong.',
    'Kesalahan tidak diketahui',
    'Tersembunyi', 'Tersembunyi+Sistem', 'Normal',
    'Alat Windows ringan untuk mengatur atribut tersembunyi dan sistem pada berkas dan folder.',
)

DATA['ms-MY'] = row(
    'Alat Atribut Fail', 'Perihal Alat Atribut Fail',
    '+ Tambah fail', '+ Tambah folder', '- Buang yang dipilih', 'x Kosongkan senarai',
    'Proses subfolder secara rekursif', 'Tetapkan tersembunyi', 'Tetapkan tersembunyi + sistem',
    'Pulihkan biasa', 'Segarkan status',
    'Sedia — tambah fail atau folder',
    'Alat Atribut Fail telah dimulakan.',
    'Petua: seret fail/folder ke tetingkap, atau klik butang Tambah fail/Tambah folder.',
    'Semua fail', 'Pilih fail (beberapa)', 'Pilih folder',
    'Pilih item yang akan dibuang dahulu.', 'Kosongkan keseluruhan senarai?',
    'Senarai kosong. Tambah fail atau folder dahulu.', 'Memproses, sila tunggu...',
    'Menambah %d item dengan seretan.', 'Menambah %d fail melalui dialog.',
    'Fail yang dipilih sudah ada dalam senarai (duplikat diabaikan).',
    'Folder ditambah: %s', 'Dibuang: %s', 'Senarai dikosongkan (%d item dibuang).',
    'Memproses: %s',
    '[OK] [%s] %s', '[OK] [%s] %s (%d subitem)', '[GAGAL] [%s] %s - %s',
    'Selesai: %d berjaya, %d gagal',
    'Selesai: %d berjaya, %d gagal (%d subitem diproses)',
    'Selesai: %d berjaya, %d gagal', 'Selesai: %d item ditetapkan ke [%s]',
    '=== Status atribut semasa ===', '====================', '%s -> [tidak boleh dibaca]',
    'Tersembunyi', 'Sistem', 'Folder', 'Biasa',
    'Status %d item disegarkan', '%d item ditambah',
    'Senarai mengandungi %d item', 'Senarai dikosongkan', 'Senarai kosong.',
    'Ralat tidak diketahui',
    'Tersembunyi', 'Tersembunyi+Sistem', 'Biasa',
    'Alat Windows ringan untuk menetapkan atribut tersembunyi dan sistem pada fail dan folder.',
)

DATA['ko-KR'] = row(
    '파일 속성 설정 도구', '파일 속성 설정 도구 정보',
    '+ 파일 추가', '+ 폴더 추가', '- 선택 항목 제거', 'x 목록 비우기',
    '하위 폴더 재귀 처리', '숨김으로 설정', '숨김 + 시스템으로 설정',
    '보통으로 복원', '상태 새로 고침',
    '준비 — 파일 또는 폴더를 추가하세요',
    '파일 속성 설정 도구가 시작되었습니다.',
    '팁: 파일/폴더를 창으로 끌어다 놓거나 «파일 추가»/«폴더 추가» 단추를 누르세요.',
    '모든 파일', '파일 선택(여러 개)', '폴더 선택',
    '제거할 항목을 먼저 선택하세요.', '목록 전체를 비울까요?',
    '목록이 비어 있습니다. 먼저 파일이나 폴더를 추가하세요.',
    '처리 중입니다. 잠시 기다려 주세요...',
    '끌어다 놓기로 %d개 항목을 추가했습니다.', '찾아보기로 %d개 파일을 추가했습니다.',
    '선택한 파일이 이미 목록에 있습니다(중복 제외).',
    '폴더 추가: %s', '제거: %s', '목록을 비웠습니다(%d개 항목 제거).',
    '처리 중: %s',
    '[확인] [%s] %s', '[확인] [%s] %s (하위 항목 %d개)', '[실패] [%s] %s - %s',
    '완료: 성공 %d건, 실패 %d건',
    '완료: 성공 %d건, 실패 %d건 (하위 항목 %d개 처리)',
    '완료: 성공 %d건, 실패 %d건', '완료: %d개 항목을 [%s](으)로 설정했습니다',
    '=== 현재 속성 상태 ===', '====================', '%s -> [읽을 수 없음]',
    '숨김', '시스템', '폴더', '보통',
    '%d개 항목의 상태를 새로 고쳤습니다', '%d개 항목을 추가했습니다',
    '목록에 %d개 항목이 있습니다', '목록을 비웠습니다', '목록이 비어 있습니다.',
    '알 수 없는 오류',
    '숨김', '숨김+시스템', '보통',
    '파일과 폴더의 숨김 및 시스템 속성을 일괄 설정하는 가벼운 Windows 도구입니다.',
)

DATA['it-IT'] = row(
    'Strumento attributi file', 'Informazioni su Strumento attributi file',
    '+ Aggiungi file', '+ Aggiungi cartella', '- Rimuovi selezionati', 'x Svuota elenco',
    'Elabora le sottocartelle in modo ricorsivo', 'Imposta nascosto',
    'Imposta nascosto + sistema', 'Ripristina normale', 'Aggiorna stato',
    'Pronto — aggiungi file o cartelle',
    'Strumento attributi file avviato.',
    'Suggerimento: trascina file/cartelle nella finestra oppure fai clic su Aggiungi file/Aggiungi cartella.',
    'Tutti i file', 'Seleziona file (multipli)', 'Seleziona cartella',
    'Seleziona prima gli elementi da rimuovere.', 'Svuotare l\'intero elenco?',
    'L\'elenco è vuoto. Aggiungi prima file o cartelle.',
    'Elaborazione in corso, attendere...',
    'Aggiunti %d elementi tramite trascinamento.', 'Aggiunti %d file tramite dialogo.',
    'I file selezionati sono già nell\'elenco (duplicati ignorati).',
    'Cartella aggiunta: %s', 'Rimosso: %s', 'Elenco svuotato (%d elementi rimossi).',
    'Elaborazione: %s',
    '[OK] [%s] %s', '[OK] [%s] %s (%d sottoelementi)', '[ERRORE] [%s] %s - %s',
    'Completato: %d riusciti, %d falliti',
    'Completato: %d riusciti, %d falliti (%d sottoelementi elaborati)',
    'Completato: %d riusciti, %d falliti', 'Completato: %d elementi impostati su [%s]',
    '=== Stato attuale degli attributi ===', '====================', '%s -> [illeggibile]',
    'Nascosto', 'Sistema', 'Cartella', 'Normale',
    'Stato aggiornato per %d elementi', 'Aggiunti %d elementi',
    'L\'elenco contiene %d elementi', 'Elenco svuotato', 'L\'elenco è vuoto.',
    'Errore sconosciuto',
    'Nascosto', 'Nascosto+Sistema', 'Normale',
    'Un leggero strumento Windows per impostare gli attributi nascosto e sistema su file e cartelle.',
)

DATA['nl-NL'] = row(
    'Bestandskenmerken-tool', 'Over Bestandskenmerken-tool',
    '+ Bestanden toevoegen', '+ Map toevoegen', '- Selectie verwijderen', 'x Lijst wissen',
    'Submappen recursief verwerken', 'Verborgen instellen', 'Verborgen + systeem instellen',
    'Normaal herstellen', 'Status vernieuwen',
    'Gereed — voeg bestanden of mappen toe',
    'Bestandskenmerken-tool gestart.',
    'Tip: sleep bestanden/mappen naar het venster of klik op Bestanden toevoegen/Map toevoegen.',
    'Alle bestanden', 'Bestanden selecteren (meerdere)', 'Map selecteren',
    'Selecteer eerst de te verwijderen items.', 'Hele lijst wissen?',
    'De lijst is leeg. Voeg eerst bestanden of mappen toe.',
    'Bezig met verwerken, even geduld...',
    '%d items toegevoegd door slepen.', '%d bestanden toegevoegd via dialoog.',
    'De geselecteerde bestanden staan al in de lijst (duplicaten overgeslagen).',
    'Map toevoegd: %s', 'Verwijderd: %s', 'Lijst gewist (%d items verwijderd).',
    'Verwerken: %s',
    '[OK] [%s] %s', '[OK] [%s] %s (%d subitems)', '[MISLUKT] [%s] %s - %s',
    'Klaar: %d geslaagd, %d mislukt',
    'Klaar: %d geslaagd, %d mislukt (%d subitems verwerkt)',
    'Klaar: %d geslaagd, %d mislukt', 'Klaar: %d items ingesteld op [%s]',
    '=== Huidige kenmerkstatus ===', '====================', '%s -> [onleesbaar]',
    'Verborgen', 'Systeem', 'Map', 'Normaal',
    'Status van %d items vernieuwd', '%d items toegevoegd',
    'De lijst bevat %d items', 'Lijst gewist', 'De lijst is leeg.',
    'Onbekende fout',
    'Verborgen', 'Verborgen+Systeem', 'Normaal',
    'Een lichte Windows-tool om verborgen- en systeemkenmerken van bestanden en mappen in te stellen.',
)

DATA['nl-BE'] = dict(DATA['nl-NL'])
DATA['nl-BE'].update({
    'btn_clear': 'x Lijst leegmaken',
    'chk_recursive': 'Submappen recursief verwerken',
    'btn_refresh': 'Status verversen',
    'dlg_open_title': 'Bestanden selecteren (meerdere)',
    'msg_clear_confirm': 'De volledige lijst leegmaken?',
    'log_cleared': 'Lijst leeggemaakt (%d items verwijderd).',
    'log_refreshed': 'Status van %d items ververst',
    'status_cleared': 'Lijst leeggemaakt',
    'a_desc': 'Een lichte Windows-tool om verborgen- en systeemkenmerken van bestanden en mappen in te stellen.',
})

DATA['vi-VN'] = row(
    'Công cụ thuộc tính tệp', 'Giới thiệu về Công cụ thuộc tính tệp',
    '+ Thêm tệp', '+ Thêm thư mục', '- Xóa mục đã chọn', 'x Xóa sạch danh sách',
    'Xử lý thư mục con đệ quy', 'Đặt thuộc tính ẩn', 'Đặt ẩn + hệ thống',
    'Khôi phục bình thường', 'Làm mới trạng thái',
    'Sẵn sàng — thêm tệp hoặc thư mục',
    'Công cụ thuộc tính tệp đã khởi động.',
    'Mẹo: kéo tệp/thư mục vào cửa sổ, hoặc nhấn nút Thêm tệp/Thêm thư mục.',
    'Tất cả tệp', 'Chọn tệp (nhiều)', 'Chọn thư mục',
    'Hãy chọn các mục cần xóa trước.', 'Xóa sạch toàn bộ danh sách?',
    'Danh sách trống. Hãy thêm tệp hoặc thư mục trước.',
    'Đang xử lý, vui lòng đợi...',
    'Đã thêm %d mục bằng kéo thả.', 'Đã thêm %d tệp qua hộp thoại.',
    'Các tệp đã chọn đã có trong danh sách (bỏ qua trùng lặp).',
    'Đã thêm thư mục: %s', 'Đã xóa: %s', 'Đã xóa sạch danh sách (%d mục).',
    'Đang xử lý: %s',
    '[OK] [%s] %s', '[OK] [%s] %s (%d mục con)', '[LỖI] [%s] %s - %s',
    'Hoàn tất: %d thành công, %d thất bại',
    'Hoàn tất: %d thành công, %d thất bại (%d mục con đã xử lý)',
    'Hoàn tất: %d thành công, %d thất bại',
    'Hoàn tất: %d mục đã đặt thành [%s]',
    '=== Trạng thái thuộc tính hiện tại ===', '====================',
    '%s -> [không đọc được]',
    'Ẩn', 'Hệ thống', 'Thư mục', 'Bình thường',
    'Đã làm mới trạng thái của %d mục', 'Đã thêm %d mục',
    'Danh sách có %d mục', 'Danh sách đã xóa sạch', 'Danh sách trống.',
    'Lỗi không xác định',
    'Ẩn', 'Ẩn+Hệ thống', 'Bình thường',
    'Công cụ Windows nhẹ để đặt thuộc tính ẩn và hệ thống cho tệp và thư mục.',
)

DATA['pl-PL'] = row(
    'Narzędzie atrybutów plików', 'O narzędziu atrybutów plików',
    '+ Dodaj pliki', '+ Dodaj folder', '- Usuń zaznaczone', 'x Wyczyść listę',
    'Przetwarzaj podfoldery rekursywnie', 'Ustaw ukryty', 'Ustaw ukryty + systemowy',
    'Przywróć normalny', 'Odśwież stan',
    'Gotowe — dodaj pliki lub foldery',
    'Narzędzie atrybutów plików uruchomione.',
    'Wskazówka: przeciągnij pliki/foldery do okna lub kliknij przycisk Dodaj pliki/Dodaj folder.',
    'Wszystkie pliki', 'Wybierz pliki (wiele)', 'Wybierz folder',
    'Najpierw zaznacz elementy do usunięcia.', 'Wyczyścić całą listę?',
    'Lista jest pusta. Najpierw dodaj pliki lub foldery.',
    'Przetwarzanie, proszę czekać...',
    'Dodano %d elementów przez przeciągnięcie.',
    'Dodano %d plików przez okno wyboru.',
    'Wybrane pliki są już na liście (pominięto duplikaty).',
    'Dodano folder: %s', 'Usunięto: %s', 'Lista wyczyszczona (usunięto %d elementów).',
    'Przetwarzanie: %s',
    '[OK] [%s] %s', '[OK] [%s] %s (%d podelementów)', '[BŁĄD] [%s] %s - %s',
    'Gotowe: %d pomyślnych, %d nieudanych',
    'Gotowe: %d pomyślnych, %d nieudanych (%d podelementów przetworzonych)',
    'Gotowe: %d pomyślnych, %d nieudanych',
    'Gotowe: %d elementów ustawiono na [%s]',
    '=== Aktualny stan atrybutów ===', '====================',
    '%s -> [nie można odczytać]',
    'Ukryty', 'Systemowy', 'Folder', 'Normalny',
    'Odświeżono stan %d elementów', 'Dodano %d elementów',
    'Lista zawiera %d elementów', 'Lista wyczyszczona', 'Lista jest pusta.',
    'Nieznany błąd',
    'Ukryty', 'Ukryty+Systemowy', 'Normalny',
    'Lekkie narzędzie Windows do zbiorczego ustawiania atrybutów ukrytego i systemowego dla plików i folderów.',
)

EXPECTED_TAGS = [
    'zh-CN', 'zh-TW', 'en-US', 'en-GB', 'es-ES', 'es-419', 'pt-PT', 'pt-BR',
    'fr-FR', 'fr-CA', 'de-DE', 'de-CH', 'ja-JP', 'ru-RU', 'ar-SA', 'id-ID',
    'ms-MY', 'ko-KR', 'it-IT', 'nl-NL', 'nl-BE', 'vi-VN', 'pl-PL',
]

FALLBACK = {
    'zh': 'zh-CN', 'zh-hans': 'zh-CN', 'zh-cn': 'zh-CN', 'zh-sg': 'zh-CN',
    'zh-hant': 'zh-TW', 'zh-tw': 'zh-TW', 'zh-hk': 'zh-TW', 'zh-mo': 'zh-TW',
    'en': 'en-US', 'en-us': 'en-US', 'en-gb': 'en-GB', 'en-ie': 'en-GB',
    'es': 'es-ES', 'es-es': 'es-ES', 'es-419': 'es-419', 'es-mx': 'es-419',
    'es-us': 'es-419', 'es-ar': 'es-419', 'es-br': 'es-419',
    'pt': 'pt-PT', 'pt-pt': 'pt-PT', 'pt-br': 'pt-BR',
    'fr': 'fr-FR', 'fr-fr': 'fr-FR', 'fr-ca': 'fr-CA',
    'de': 'de-DE', 'de-de': 'de-DE', 'de-at': 'de-DE', 'de-ch': 'de-CH',
    'ja': 'ja-JP', 'ja-jp': 'ja-JP',
    'ru': 'ru-RU', 'ru-ru': 'ru-RU',
    'ar': 'ar-SA', 'ar-sa': 'ar-SA', 'ar-eg': 'ar-SA',
    'id': 'id-ID', 'id-id': 'id-ID', 'ms': 'ms-MY', 'ms-my': 'ms-MY',
    'ko': 'ko-KR', 'ko-kr': 'ko-KR',
    'it': 'it-IT', 'it-it': 'it-IT',
    'nl': 'nl-NL', 'nl-nl': 'nl-NL', 'nl-be': 'nl-BE',
    'vi': 'vi-VN', 'vi-vn': 'vi-VN',
    'pl': 'pl-PL', 'pl-pl': 'pl-PL',
}


def placeholders(s):
    return tuple(re.findall(r'%[-+#0 ]*[0-9.]*[a-zA-Z]', s))


def build():
    assert list(DATA.keys()) == EXPECTED_TAGS, list(DATA.keys())

    calc = {e['tag']: e for e in json.load(
        open(os.path.join(ROOT, 'calculator', 'locales.json'), encoding='utf-8'))}
    pack = {e['tag']: e for e in json.load(
        open(os.path.join(ROOT, 'AutoPacker_cpp', 'locales.json'), encoding='utf-8'))}

    base = DATA['zh-CN']
    out = []
    for tag in EXPECTED_TAGS:
        app = DATA[tag]
        assert set(app.keys()) == set(APP_KEYS), (tag, set(APP_KEYS) ^ set(app.keys()))
        assert len(app) == len(base), tag
        # 占位符一致性
        for k in APP_KEYS:
            assert placeholders(app[k]) == placeholders(base[k]), (tag, k, app[k], base[k])
        # de-CH 不得出现 ß
        if tag == 'de-CH':
            for k, v in app.items():
                assert 'ß' not in v, (tag, k, v)

        # 元数据优先复用已有项目，缺项时回退到 calculator 或内置默认值，
        # 避免外部项目的语言资源增减影响本项目构建。
        c = calc.get(tag, {})
        p = pack.get(tag, {})
        fallback_font = {
            'zh-CN': 'Microsoft YaHei UI', 'zh-TW': 'Microsoft JhengHei UI',
            'ja-JP': 'Yu Gothic UI', 'ko-KR': 'Malgun Gothic',
        }.get(tag, 'Segoe UI')
        row_out = {
            'tag': tag,
            'lcid': p.get('lcid') or c.get('lcid') or '0409',
            'name': p.get('name') or c.get('name') or tag,
            'rtl': p.get('rtl', c.get('rtl', False)),
            'font': p.get('font') or fallback_font,
            'menu_lang': p.get('menu_lang') or c.get('m_lang') or 'Language',
            'menu_auto': p.get('menu_auto') or c.get('m_auto') or 'Follow system',
            'menu_github': c.get('m_github') or 'GitHub repository',
            'a_author': c.get('a_author') or 'Author',
            'a_repo': c.get('a_repo') or 'Project URL',
            'a_ok': c.get('a_ok') or 'OK',
        }
        row_out.update(app)
        out.append(row_out)

    with open(os.path.join(HERE, 'locales.json'), 'w', encoding='utf-8') as f:
        json.dump(out, f, ensure_ascii=False, indent=2)
        f.write('\n')

    with open(os.path.join(HERE, 'locales.py'), 'w', encoding='utf-8') as f:
        f.write('# -*- coding: utf-8 -*-\n')
        f.write('# 由 gen_locales.py 自动生成，请勿手工编辑。\n')
        f.write('AUTHOR = %r\nREPO_URL = %r\n\n' % (AUTHOR, REPO_URL))
        f.write('LOCALES = ' + pprint.pformat({e['tag']: e for e in out},
                                              width=110, sort_dicts=False) + '\n\n')
        f.write('TAGS = ' + pprint.pformat(EXPECTED_TAGS, width=110) + '\n\n')
        f.write('FALLBACK = ' + pprint.pformat(FALLBACK, width=110, sort_dicts=False) + '\n')

    # PyInstaller version resource: 23 个语言块，作者与仓库链接写入全部变体
    tables = []
    translations = []
    for e in out:
        code = e['lcid'] + '04b0'
        lang_id = int(e['lcid'], 16)
        translations.extend([lang_id, 1200])
        def q(s):
            return repr(s)
        tables.append(
            "      StringTable(\n"
            "        %s,\n"
            "        [StringStruct('CompanyName', %s),\n"
            "         StringStruct('FileDescription', %s),\n"
            "         StringStruct('FileVersion', '1.3.0.0'),\n"
            "         StringStruct('InternalName', 'FileAttrTool'),\n"
            "         StringStruct('LegalCopyright', %s),\n"
            "         StringStruct('OriginalFilename', 'FileAttrTool_new.exe'),\n"
            "         StringStruct('ProductName', %s),\n"
            "         StringStruct('ProductVersion', '1.3.0.0'),\n"
            "         StringStruct('Comments', %s),\n"
            "         StringStruct('PrivateBuild', %s)]\n"
            "      )" % (q(code), q(AUTHOR), q(e['title']), q(AUTHOR),
                          q(e['title']), q(REPO_URL), q(REPO_URL)))
    version_src = (
        "# 由 gen_locales.py 自动生成，请勿手工编辑。\n"
        "VSVersionInfo(\n"
        "  ffi=FixedFileInfo(\n"
        "    filevers=(1, 3, 0, 0),\n"
        "    prodvers=(1, 3, 0, 0),\n"
        "    mask=0x3f,\n"
        "    flags=0x0,\n"
        "    OS=0x40004,\n"
        "    fileType=0x1,\n"
        "    subtype=0x0,\n"
        "    date=(0, 0)\n"
        "  ),\n"
        "  kids=[\n"
        "    StringFileInfo([\n" + ',\n'.join(tables) + "\n    ]),\n"
        "    VarFileInfo([VarStruct('Translation', " +
        repr(translations) + ")])\n"
        "  ]\n"
        ")\n"
    )
    with open(os.path.join(HERE, 'version.txt'), 'w', encoding='utf-8') as f:
        f.write(version_src)

    print('OK: %d locales, %d fields each -> locales.json / locales.py / version.txt' %
          (len(out), len(out[0])))


if __name__ == '__main__':
    build()
