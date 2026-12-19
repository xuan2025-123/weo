#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
FileAttrTool v2 (PyQt5) 多语言资源生成器
========================================
产出 locales.json / locales.py / version.txt。
语言标签 23 个（标准 BCP 47），元数据 tag/lcid/name/rtl/font/菜单与关于通用字段
复用 ../FileAttrTool/locales.json，保证与 v1 及同系列工具一致。

校验：
  * 每种语言字段数一致
  * %d/%s 占位符序列与 zh-CN 基准一致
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

META_KEYS = ['tag', 'lcid', 'name', 'rtl', 'font',
             'menu_lang', 'menu_auto', 'menu_github',
             'a_author', 'a_repo', 'a_ok']

APP_KEYS = [
    'title', 'menu_about',
    'lbl_dir', 'btn_browse', 'btn_refresh',
    'chk_system_files', 'btn_folder_options',
    'grp_file_list', 'hdr_name', 'hdr_size', 'hdr_type', 'hdr_attr',
    'hdr_modified', 'type_folder', 'type_file',
    'grp_file_attr', 'chk_readonly', 'chk_hidden', 'chk_system', 'chk_archive',
    'btn_apply', 'btn_clear_selection', 'lbl_quick',
    'btn_hide', 'btn_unhide', 'btn_readonly', 'btn_unreadonly',
    'tip_double', 'tip_system_red', 'status_ready',
    'dlg_dir_title', 'err_title', 'err_dir_missing', 'err_perm_title',
    'err_perm', 'err_load', 'err_stat', 'err_folder_opts', 'tip_title',
    'err_no_select', 'confirm_title', 'confirm_apply', 'confirm_quick',
    'done_title', 'result_mixed', 'success_title', 'result_ok',
    'result_quick_mixed', 'result_quick_ok',
    'status_counts', 'status_sys', 'status_current',
    'act_hidden', 'act_unhidden', 'act_readonly', 'act_unreadonly',
    'a_desc',
]


def row(*values):
    assert len(values) == len(APP_KEYS), (len(values), len(APP_KEYS))
    return dict(zip(APP_KEYS, values))


DATA = {}

DATA['zh-CN'] = row(
    '文件属性工具 v2.0', '关于文件属性工具',
    '目录:', '浏览', '刷新', '显示系统文件', '打开文件夹选项',
    '文件列表', '文件名', '大小', '类型', '属性', '修改时间', '文件夹', '文件',
    '文件属性', '只读 (R)', '隐藏 (H)', '系统 (S)', '存档 (A)',
    '应用属性', '取消选择', '快捷操作:',
    '设为隐藏', '取消隐藏', '设为只读', '取消只读',
    '提示：双击文件夹进入', '系统文件以红色显示', '就绪',
    '选择目录', '错误', '目录不存在: %s', '权限错误', '没有权限访问该目录',
    '加载目录时出错: %s', '无法读取文件属性: %s', '无法打开文件夹选项: %s',
    '提示', '请先选择文件', '确认', '确定要修改所选文件的属性吗？',
    '确定要将所选文件%s吗？', '完成',
    '成功修改 %d 个文件\n失败 %d 个文件', '成功', '已成功修改 %d 个文件的属性',
    '成功%s %d 个文件\n失败 %d 个文件', '已成功%s %d 个文件',
    '%d 个文件夹, %d 个文件', '%d 个系统文件', '当前: %s',
    '隐藏', '取消隐藏', '设为只读', '取消只读',
    '轻量 Windows 工具，用于查看与修改文件/文件夹的隐藏、系统、只读与存档属性。',
)

DATA['zh-TW'] = row(
    '檔案屬性工具 v2.0', '關於檔案屬性工具',
    '目錄:', '瀏覽', '重新整理', '顯示系統檔案', '開啟資料夾選項',
    '檔案清單', '檔名', '大小', '類型', '屬性', '修改時間', '資料夾', '檔案',
    '檔案属性', '唯讀 (R)', '隱藏 (H)', '系統 (S)', '封存 (A)',
    '套用屬性', '取消選取', '快速操作:',
    '設為隱藏', '取消隱藏', '設為唯讀', '取消唯讀',
    '提示：按兩下資料夾進入', '系統檔案以紅色顯示', '就緒',
    '選擇資料夾', '錯誤', '資料夾不存在: %s', '權限錯誤', '沒有權限存取該資料夾',
    '載入資料夾時出錯: %s', '無法讀取檔案屬性: %s', '無法開啟資料夾選項: %s',
    '提示', '請先選取檔案', '確認', '確定要修改所選檔案的屬性嗎？',
    '確定要將所選檔案%s嗎？', '完成',
    '成功修改 %d 個檔案\n失敗 %d 個檔案', '成功', '已成功修改 %d 個檔案的屬性',
    '成功%s %d 個檔案\n失敗 %d 個檔案', '已成功%s %d 個檔案',
    '%d 個資料夾, %d 個檔案', '%d 個系統檔案', '目前: %s',
    '隱藏', '取消隱藏', '設為唯讀', '取消唯讀',
    '輕量 Windows 工具，用於檢視與修改檔案/資料夾的隱藏、系統、唯讀與封存屬性。',
)

DATA['en-US'] = row(
    'File Attribute Tool v2.0', 'About File Attribute Tool',
    'Directory:', 'Browse', 'Refresh', 'Show system files', 'Open Folder Options',
    'File List', 'Name', 'Size', 'Type', 'Attributes', 'Modified', 'Folder', 'File',
    'File Attributes', 'Read-only (R)', 'Hidden (H)', 'System (S)', 'Archive (A)',
    'Apply Attributes', 'Clear Selection', 'Quick actions:',
    'Set Hidden', 'Clear Hidden', 'Set Read-only', 'Clear Read-only',
    'Tip: double-click a folder to enter', 'System files are shown in red', 'Ready',
    'Select Directory', 'Error', 'Directory does not exist: %s', 'Permission Error',
    'Access to this directory is denied', 'Error loading directory: %s',
    'Unable to read file attributes: %s', 'Unable to open Folder Options: %s',
    'Hint', 'Please select a file first', 'Confirm',
    'Are you sure you want to change the attributes of the selected files?',
    'Are you sure you want to %s the selected files?', 'Done',
    '%d file(s) modified successfully\n%d failed', 'Success',
    'Attributes of %d file(s) modified successfully',
    '%s applied to %d file(s)\n%d failed', '%s applied to %d file(s) successfully',
    '%d folder(s), %d file(s)', '%d system file(s)', 'Current: %s',
    'hide', 'unhide', 'set read-only', 'clear read-only',
    'A lightweight Windows tool for viewing and changing the hidden, system, read-only and archive attributes of files and folders.',
)

DATA['en-GB'] = row(
    'File Attribute Tool v2.0', 'About File Attribute Tool',
    'Directory:', 'Browse', 'Refresh', 'Show system files', 'Open Folder Options',
    'File List', 'Name', 'Size', 'Type', 'Attributes', 'Modified', 'Folder', 'File',
    'File Attributes', 'Read-only (R)', 'Hidden (H)', 'System (S)', 'Archive (A)',
    'Apply Attributes', 'Clear Selection', 'Quick actions:',
    'Set Hidden', 'Clear Hidden', 'Set Read-only', 'Clear Read-only',
    'Tip: double-click a folder to enter it', 'System files are shown in red', 'Ready',
    'Select Directory', 'Error', 'Directory does not exist: %s', 'Permission Error',
    'Access to this directory is denied', 'Error loading directory: %s',
    'Unable to read file attributes: %s', 'Unable to open Folder Options: %s',
    'Hint', 'Please select a file first', 'Confirm',
    'Are you sure you want to change the attributes of the selected files?',
    'Are you sure you want to %s the selected files?', 'Done',
    '%d file(s) modified successfully\n%d failed', 'Success',
    'Attributes of %d file(s) modified successfully',
    '%s applied to %d file(s)\n%d failed', '%s applied to %d file(s) successfully',
    '%d folder(s), %d file(s)', '%d system file(s)', 'Current: %s',
    'hide', 'unhide', 'set read-only', 'clear read-only',
    'A lightweight Windows utility for viewing and changing the hidden, system, read-only and archive attributes of files and folders.',
)

DATA['es-ES'] = row(
    'Herramienta de atributos de archivos v2.0',
    'Acerca de Herramienta de atributos de archivos',
    'Directorio:', 'Examinar', 'Actualizar', 'Mostrar archivos del sistema',
    'Abrir opciones de carpeta', 'Lista de archivos', 'Nombre', 'Tamaño', 'Tipo',
    'Atributos', 'Modificado', 'Carpeta', 'Archivo', 'Atributos de archivo',
    'Solo lectura (R)', 'Oculto (H)', 'Sistema (S)', 'Archivado (A)',
    'Aplicar atributos', 'Borrar selección', 'Acciones rápidas:',
    'Ocultar', 'Mostrar', 'Establecer solo lectura', 'Quitar solo lectura',
    'Consejo: haga doble clic en una carpeta para entrar',
    'Los archivos del sistema se muestran en rojo', 'Listo', 'Seleccionar directorio',
    'Error', 'El directorio no existe: %s', 'Error de permisos',
    'No tiene permiso para acceder a este directorio',
    'Error al cargar el directorio: %s', 'No se pudieron leer los atributos del archivo: %s',
    'No se pudieron abrir las opciones de carpeta: %s', 'Sugerencia',
    'Seleccione primero un archivo', 'Confirmar',
    '¿Seguro que desea cambiar los atributos de los archivos seleccionados?',
    '¿Seguro que desea %s los archivos seleccionados?', 'Completado',
    '%d archivo(s) modificado(s) correctamente\n%d fallidos', 'Correcto',
    'Atributos de %d archivo(s) modificados correctamente',
    '%s aplicado a %d archivo(s)\n%d fallidos',
    '%s aplicado correctamente a %d archivo(s)',
    '%d carpeta(s), %d archivo(s)', '%d archivo(s) del sistema', 'Actual: %s',
    'ocultar', 'mostrar', 'establecer solo lectura', 'quitar solo lectura',
    'Una herramienta ligera de Windows para ver y cambiar los atributos oculto, sistema, solo lectura y archivado de archivos y carpetas.',
)

DATA['es-419'] = row(
    'Herramienta de atributos de archivos v2.0',
    'Acerca de Herramienta de atributos de archivos',
    'Directorio:', 'Examinar', 'Actualizar', 'Mostrar archivos del sistema',
    'Abrir opciones de carpeta', 'Lista de archivos', 'Nombre', 'Tamaño', 'Tipo',
    'Atributos', 'Modificado', 'Carpeta', 'Archivo', 'Atributos de archivo',
    'Solo lectura (R)', 'Oculto (H)', 'Sistema (S)', 'Archivado (A)',
    'Aplicar atributos', 'Borrar selección', 'Acciones rápidas:',
    'Ocultar', 'Mostrar', 'Poner solo lectura', 'Quitar solo lectura',
    'Consejo: haz doble clic en una carpeta para entrar',
    'Los archivos del sistema se muestran en rojo', 'Listo', 'Seleccionar directorio',
    'Error', 'El directorio no existe: %s', 'Error de permisos',
    'No tienes permiso para acceder a este directorio',
    'Error al cargar el directorio: %s', 'No se pudieron leer los atributos del archivo: %s',
    'No se pudieron abrir las opciones de carpeta: %s', 'Sugerencia',
    'Selecciona primero un archivo', 'Confirmar',
    '¿Seguro que quieres cambiar los atributos de los archivos seleccionados?',
    '¿Seguro que quieres %s los archivos seleccionados?', 'Completado',
    '%d archivo(s) modificado(s) correctamente\n%d fallidos', 'Correcto',
    'Atributos de %d archivo(s) modificados correctamente',
    '%s aplicado a %d archivo(s)\n%d fallidos',
    '%s aplicado correctamente a %d archivo(s)',
    '%d carpeta(s), %d archivo(s)', '%d archivo(s) del sistema', 'Actual: %s',
    'ocultar', 'mostrar', 'poner solo lectura', 'quitar solo lectura',
    'Una herramienta ligera de Windows para ver y cambiar los atributos oculto, sistema, solo lectura y archivado de archivos y carpetas.',
)

DATA['pt-PT'] = row(
    'Ferramenta de Atributos de Ficheiros v2.0',
    'Acerca da Ferramenta de Atributos de Ficheiros',
    'Diretório:', 'Procurar', 'Atualizar', 'Mostrar ficheiros do sistema',
    'Abrir opções de pasta', 'Lista de ficheiros', 'Nome', 'Tamanho', 'Tipo',
    'Atributos', 'Modificado', 'Pasta', 'Ficheiro', 'Atributos de ficheiro',
    'Só leitura (R)', 'Oculto (H)', 'Sistema (S)', 'Arquivo (A)',
    'Aplicar atributos', 'Limpar seleção', 'Ações rápidas:',
    'Ocultar', 'Mostrar', 'Definir só leitura', 'Remover só leitura',
    'Dica: faça duplo clique numa pasta para entrar',
    'Os ficheiros do sistema são apresentados a vermelho', 'Pronto',
    'Selecionar diretório', 'Erro', 'O diretório não existe: %s',
    'Erro de permissão', 'Não tem permissão para aceder a este diretório',
    'Erro ao carregar o diretório: %s', 'Não foi possível ler os atributos do ficheiro: %s',
    'Não foi possível abrir as opções de pasta: %s', 'Aviso',
    'Selecione primeiro um ficheiro', 'Confirmar',
    'Tem a certeza de que deseja alterar os atributos dos ficheiros selecionados?',
    'Tem a certeza de que deseja %s os ficheiros selecionados?', 'Concluído',
    '%d ficheiro(s) modificado(s) com sucesso\n%d falharam', 'Sucesso',
    'Atributos de %d ficheiro(s) modificados com sucesso',
    '%s aplicado a %d ficheiro(s)\n%d falharam',
    '%s aplicado com sucesso a %d ficheiro(s)',
    '%d pasta(s), %d ficheiro(s)', '%d ficheiro(s) do sistema', 'Atual: %s',
    'ocultar', 'mostrar', 'definir só leitura', 'remover só leitura',
    'Uma ferramenta Windows leve para ver e alterar os atributos oculto, sistema, só leitura e arquivo de ficheiros e pastas.',
)

DATA['pt-BR'] = row(
    'Ferramenta de Atributos de Arquivos v2.0',
    'Sobre a Ferramenta de Atributos de Arquivos',
    'Diretório:', 'Procurar', 'Atualizar', 'Mostrar arquivos do sistema',
    'Abrir opções de pasta', 'Lista de arquivos', 'Nome', 'Tamanho', 'Tipo',
    'Atributos', 'Modificado', 'Pasta', 'Arquivo', 'Atributos do arquivo',
    'Somente leitura (R)', 'Oculto (H)', 'Sistema (S)', 'Arquivo (A)',
    'Aplicar atributos', 'Limpar seleção', 'Ações rápidas:',
    'Ocultar', 'Mostrar', 'Definir somente leitura', 'Remover somente leitura',
    'Dica: clique duas vezes numa pasta para entrar',
    'Os arquivos do sistema são exibidos em vermelho', 'Pronto',
    'Selecionar diretório', 'Erro', 'O diretório não existe: %s',
    'Erro de permissão', 'Você não tem permissão para acessar este diretório',
    'Erro ao carregar o diretório: %s', 'Não foi possível ler os atributos do arquivo: %s',
    'Não foi possível abrir as opções de pasta: %s', 'Aviso',
    'Selecione primeiro um arquivo', 'Confirmar',
    'Tem certeza de que deseja alterar os atributos dos arquivos selecionados?',
    'Tem certeza de que deseja %s os arquivos selecionados?', 'Concluído',
    '%d arquivo(s) modificado(s) com sucesso\n%d falharam', 'Sucesso',
    'Atributos de %d arquivo(s) modificados com sucesso',
    '%s aplicado a %d arquivo(s)\n%d falharam',
    '%s aplicado com sucesso a %d arquivo(s)',
    '%d pasta(s), %d arquivo(s)', '%d arquivo(s) do sistema', 'Atual: %s',
    'ocultar', 'mostrar', 'definir somente leitura', 'remover somente leitura',
    'Uma ferramenta Windows leve para ver e alterar os atributos oculto, sistema, somente leitura e arquivo de arquivos e pastas.',
)

DATA['fr-FR'] = row(
    'Outil des attributs de fichiers v2.0',
    "À propos de l'outil des attributs de fichiers",
    'Dossier :', 'Parcourir', 'Actualiser', 'Afficher les fichiers système',
    'Ouvrir les options des dossiers', 'Liste des fichiers', 'Nom', 'Taille', 'Type',
    'Attributs', 'Modifié le', 'Dossier', 'Fichier', 'Attributs du fichier',
    'Lecture seule (R)', 'Masqué (H)', 'Système (S)', 'Archive (A)',
    'Appliquer les attributs', 'Effacer la sélection', 'Actions rapides :',
    'Masquer', 'Afficher', 'Définir en lecture seule', 'Retirer la lecture seule',
    'Astuce : double-cliquez sur un dossier pour y entrer',
    'Les fichiers système sont affichés en rouge', 'Prêt', 'Sélectionner un dossier',
    'Erreur', "Le dossier n'existe pas : %s", "Erreur d'autorisation",
    'Accès refusé à ce dossier', 'Erreur lors du chargement du dossier : %s',
    'Impossible de lire les attributs du fichier : %s',
    "Impossible d'ouvrir les options des dossiers : %s", 'Indication',
    "Veuillez d'abord sélectionner un fichier", 'Confirmation',
    'Voulez-vous vraiment modifier les attributs des fichiers sélectionnés ?',
    'Voulez-vous vraiment %s les fichiers sélectionnés ?', 'Terminé',
    '%d fichier(s) modifié(s) avec succès\n%d échec(s)', 'Succès',
    'Attributs de %d fichier(s) modifiés avec succès',
    '%s appliqué à %d fichier(s)\n%d échec(s)',
    '%s appliqué avec succès à %d fichier(s)',
    '%d dossier(s), %d fichier(s)', '%d fichier(s) système', 'Actuel : %s',
    'masquer', 'afficher', 'définir en lecture seule', 'retirer la lecture seule',
    'Un outil Windows léger pour afficher et modifier les attributs masqué, système, lecture seule et archive des fichiers et dossiers.',
)

DATA['fr-CA'] = row(
    'Outil des attributs de fichiers v2.0',
    "À propos de l'outil des attributs de fichiers",
    'Dossier :', 'Parcourir', 'Actualiser', 'Afficher les fichiers système',
    'Ouvrir les options des dossiers', 'Liste des fichiers', 'Nom', 'Taille', 'Type',
    'Attributs', 'Modifié le', 'Dossier', 'Fichier', 'Attributs du fichier',
    'Lecture seule (R)', 'Masqué (H)', 'Système (S)', 'Archive (A)',
    'Appliquer les attributs', 'Effacer la sélection', 'Actions rapides :',
    'Masquer', 'Afficher', 'Définir en lecture seule', 'Retirer la lecture seule',
    'Astuce : double-cliquez sur un dossier pour y entrer',
    'Les fichiers système sont affichés en rouge', 'Prêt', 'Sélectionner un dossier',
    'Erreur', "Le dossier n'existe pas : %s", "Erreur d'autorisation",
    "Vous n'avez pas accès à ce dossier", 'Erreur lors du chargement du dossier : %s',
    'Impossible de lire les attributs du fichier : %s',
    "Impossible d'ouvrir les options des dossiers : %s", 'Remarque',
    'Veuillez d’abord sélectionner un fichier', 'Confirmation',
    'Voulez-vous vraiment modifier les attributs des fichiers sélectionnés ?',
    'Voulez-vous vraiment %s les fichiers sélectionnés ?', 'Terminé',
    '%d fichier(s) modifié(s) avec succès\n%d échec(s)', 'Succès',
    'Attributs de %d fichier(s) modifiés avec succès',
    '%s appliqué à %d fichier(s)\n%d échec(s)',
    '%s appliqué avec succès à %d fichier(s)',
    '%d dossier(s), %d fichier(s)', '%d fichier(s) système', 'Actuel : %s',
    'masquer', 'afficher', 'définir en lecture seule', 'retirer la lecture seule',
    'Un outil Windows léger pour afficher et modifier les attributs masqué, système, lecture seule et archive des fichiers et dossiers.',
)

DATA['de-DE'] = row(
    'Dateiattribut-Werkzeug v2.0', 'Über Dateiattribut-Werkzeug',
    'Verzeichnis:', 'Durchsuchen', 'Aktualisieren', 'Systemdateien anzeigen',
    'Ordneroptionen öffnen', 'Dateiliste', 'Name', 'Größe', 'Typ', 'Attribute',
    'Geändert', 'Ordner', 'Datei', 'Dateiattribute', 'Schreibgeschützt (R)',
    'Versteckt (H)', 'System (S)', 'Archiv (A)', 'Attribute anwenden',
    'Auswahl aufheben', 'Schnellaktionen:', 'Verstecken', 'Sichtbar machen',
    'Schreibgeschützt setzen', 'Schreibschutz aufheben',
    'Tipp: Doppelklick auf einen Ordner öffnet ihn',
    'Systemdateien werden rot angezeigt', 'Bereit', 'Verzeichnis auswählen',
    'Fehler', 'Verzeichnis existiert nicht: %s', 'Berechtigungsfehler',
    'Kein Zugriff auf dieses Verzeichnis',
    'Fehler beim Laden des Verzeichnisses: %s',
    'Dateiattribute konnten nicht gelesen werden: %s',
    'Ordneroptionen konnten nicht geöffnet werden: %s', 'Hinweis',
    'Bitte zuerst eine Datei auswählen', 'Bestätigen',
    'Möchten Sie die Attribute der ausgewählten Dateien wirklich ändern?',
    'Möchten Sie die ausgewählten Dateien wirklich %s?', 'Fertig',
    '%d Datei(en) erfolgreich geändert\n%d fehlgeschlagen', 'Erfolg',
    'Attribute von %d Datei(en) erfolgreich geändert',
    '%s auf %d Datei(en) angewendet\n%d fehlgeschlagen',
    '%s erfolgreich auf %d Datei(en) angewendet',
    '%d Ordner, %d Dateien', '%d Systemdatei(en)', 'Aktuell: %s',
    'verstecken', 'sichtbar machen', 'schreibgeschützt setzen',
    'Schreibschutz aufheben',
    'Ein schlankes Windows-Werkzeug zum Anzeigen und Ändern der Attribute versteckt, system, schreibgeschützt und archiv von Dateien und Ordnern.',
)

DATA['de-CH'] = dict(DATA['de-DE'])

DATA['ja-JP'] = row(
    'ファイル属性ツール v2.0', 'ファイル属性ツールについて',
    'フォルダー:', '参照', '更新', 'システムファイルを表示', 'フォルダーオプションを開く',
    'ファイル一覧', '名前', 'サイズ', '種類', '属性', '更新日時', 'フォルダー', 'ファイル',
    'ファイル属性', '読み取り専用 (R)', '隠しファイル (H)', 'システム (S)',
    'アーカイブ (A)', '属性を適用', '選択を解除', 'クイック操作:',
    '隠す', '表示する', '読み取り専用にする', '読み取り専用を解除',
    'ヒント: フォルダーをダブルクリックして開きます',
    'システムファイルは赤色で表示されます', '準備完了', 'フォルダーを選択',
    'エラー', 'フォルダーが存在しません: %s', 'アクセスエラー',
    'このフォルダーへのアクセス権限がありません',
    'フォルダーの読み込み中にエラー: %s', 'ファイル属性を読み取れません: %s',
    'フォルダーオプションを開けません: %s', '通知', '先にファイルを選択してください',
    '確認', '選択したファイルの属性を変更してもよろしいですか？',
    '選択したファイルを%sしてもよろしいですか？', '完了',
    '%d 個のファイルを変更しました\n%d 個失敗しました', '成功',
    '%d 個のファイルの属性を変更しました',
    '%sを %d 個のファイルに適用しました\n%d 個失敗しました',
    '%sを %d 個のファイルに適用しました',
    '%d 個のフォルダー, %d 個のファイル', '%d 個のシステムファイル', '現在: %s',
    '隠す', '表示する', '読み取り専用にする', '読み取り専用を解除',
    'ファイルやフォルダーの隠し・システム・読み取り専用・アーカイブ属性を表示・変更する軽量 Windows ツールです。',
)

DATA['ru-RU'] = row(
    'Утилита атрибутов файлов v2.0', 'О программе «Утилита атрибутов файлов»',
    'Каталог:', 'Обзор', 'Обновить', 'Показывать системные файлы',
    'Открыть параметры папок', 'Список файлов', 'Имя', 'Размер', 'Тип',
    'Атрибуты', 'Изменён', 'Папка', 'Файл', 'Атрибуты файла',
    'Только для чтения (R)', 'Скрытый (H)', 'Системный (S)', 'Архивный (A)',
    'Применить атрибуты', 'Снять выделение', 'Быстрые действия:',
    'Скрыть', 'Показать', 'Установить «только для чтения»',
    'Снять «только для чтения»',
    'Подсказка: дважды щёлкните папку, чтобы войти',
    'Системные файлы показаны красным', 'Готово', 'Выбрать каталог',
    'Ошибка', 'Каталог не существует: %s', 'Ошибка доступа',
    'Нет прав доступа к этому каталогу', 'Ошибка загрузки каталога: %s',
    'Не удалось прочитать атрибуты файла: %s',
    'Не удалось открыть параметры папок: %s', 'Внимание',
    'Сначала выберите файл', 'Подтверждение',
    'Вы действительно хотите изменить атрибуты выбранных файлов?',
    'Вы действительно хотите %s выбранные файлы?', 'Готово',
    '%d файл(ов) успешно изменено\n%d ошибок', 'Успешно',
    'Атрибуты %d файл(ов) успешно изменены',
    '%s применено к %d файл(ам)\n%d ошибок',
    '%s успешно применено к %d файл(ам)',
    '%d папок, %d файлов', '%d системных файлов', 'Текущий: %s',
    'скрыть', 'показать', 'установить «только для чтения»',
    'снять «только для чтения»',
    'Лёгкая утилита Windows для просмотра и изменения атрибутов «скрытый», «системный», «только для чтения» и «архивный» у файлов и папок.',
)

DATA['ar-SA'] = row(
    'أداة خصائص الملفات v2.0', 'حول أداة خصائص الملفات',
    'المجلد:', 'استعراض', 'تحديث', 'إظهار ملفات النظام', 'فتح خيارات المجلد',
    'قائمة الملفات', 'الاسم', 'الحجم', 'النوع', 'الخصائص', 'تاريخ التعديل',
    'مجلد', 'ملف', 'خصائص الملف', 'للقراءة فقط (R)', 'مخفي (H)', 'نظام (S)',
    'أرشيف (A)', 'تطبيق الخصائص', 'إلغاء التحديد', 'إجراءات سريعة:',
    'إخفاء', 'إظهار', 'تعيين للقراءة فقط', 'إلغاء القراءة فقط',
    'تلميح: انقر نقرًا مزدوجًا على مجلد للدخول',
    'تظهر ملفات النظام باللون الأحمر', 'جاهز', 'اختيار مجلد', 'خطأ',
    'المجلد غير موجود: %s', 'خطأ في الأذونات',
    'لا تملك إذنًا للوصول إلى هذا المجلد', 'خطأ في تحميل المجلد: %s',
    'تعذرت قراءة خصائص الملف: %s', 'تعذر فتح خيارات المجلد: %s', 'تنبيه',
    'يرجى تحديد ملف أولًا', 'تأكيد',
    'هل تريد بالتأكيد تغيير خصائص الملفات المحددة؟',
    'هل تريد بالتأكيد %s الملفات المحددة؟', 'اكتمل',
    'تم تعديل %d ملف(ات) بنجاح\nفشل %d', 'نجاح',
    'تم تعديل خصائص %d ملف(ات) بنجاح',
    'تم تطبيق %s على %d ملف(ات)\nفشل %d',
    'تم تطبيق %s بنجاح على %d ملف(ات)',
    '%d مجلد(ات), %d ملف(ات)', '%d ملف(ات) نظام', 'الحالي: %s',
    'إخفاء', 'إظهار', 'تعيين للقراءة فقط', 'إلغاء القراءة فقط',
    'أداة Windows خفيفة لعرض وتغيير خصائص الإخفاء والنظام والقراءة فقط والأرشيف للملفات والمجلدات.',
)

DATA['id-ID'] = row(
    'Alat Atribut Berkas v2.0', 'Tentang Alat Atribut Berkas',
    'Direktori:', 'Jelajahi', 'Segarkan', 'Tampilkan berkas sistem',
    'Buka Opsi Folder', 'Daftar Berkas', 'Nama', 'Ukuran', 'Jenis', 'Atribut',
    'Diubah', 'Folder', 'Berkas', 'Atribut Berkas', 'Hanya baca (R)',
    'Tersembunyi (H)', 'Sistem (S)', 'Arsip (A)', 'Terapkan atribut',
    'Hapus pilihan', 'Tindakan cepat:', 'Sembunyikan', 'Tampilkan',
    'Atur hanya baca', 'Hapus hanya baca',
    'Tips: klik dua kali folder untuk masuk',
    'Berkas sistem ditampilkan berwarna merah', 'Siap', 'Pilih direktori',
    'Kesalahan', 'Direktori tidak ada: %s', 'Kesalahan izin',
    'Anda tidak memiliki izin mengakses direktori ini',
    'Kesalahan memuat direktori: %s', 'Tidak dapat membaca atribut berkas: %s',
    'Tidak dapat membuka Opsi Folder: %s', 'Petunjuk',
    'Pilih berkas terlebih dahulu', 'Konfirmasi',
    'Yakin ingin mengubah atribut berkas yang dipilih?',
    'Yakin ingin %s berkas yang dipilih?', 'Selesai',
    '%d berkas berhasil diubah\n%d gagal', 'Berhasil',
    'Atribut %d berkas berhasil diubah',
    '%s diterapkan pada %d berkas\n%d gagal',
    '%s berhasil diterapkan pada %d berkas',
    '%d folder, %d berkas', '%d berkas sistem', 'Saat ini: %s',
    'sembunyikan', 'tampilkan', 'atur hanya baca', 'hapus hanya baca',
    'Alat Windows ringan untuk melihat dan mengubah atribut tersembunyi, sistem, hanya baca, dan arsip pada berkas dan folder.',
)

DATA['ms-MY'] = row(
    'Alat Atribut Fail v2.0', 'Perihal Alat Atribut Fail',
    'Direktori:', 'Teroka', 'Segar semula', 'Tunjuk fail sistem',
    'Buka Pilihan Folder', 'Senarai Fail', 'Nama', 'Saiz', 'Jenis', 'Atribut',
    'Diubah', 'Folder', 'Fail', 'Atribut Fail', 'Baca sahaja (R)',
    'Tersembunyi (H)', 'Sistem (S)', 'Arkib (A)', 'Guna atribut',
    'Kosongkan pilihan', 'Tindakan pantas:', 'Sembunyikan', 'Tunjuk',
    'Tetap baca sahaja', 'Buang baca sahaja',
    'Petua: klik dua kali folder untuk masuk',
    'Fail sistem dipaparkan dengan warna merah', 'Sedia', 'Pilih direktori',
    'Ralat', 'Direktori tidak wujud: %s', 'Ralat kebenaran',
    'Anda tidak mempunyai kebenaran untuk mengakses direktori ini',
    'Ralat memuat direktori: %s', 'Tidak dapat membaca atribut fail: %s',
    'Tidak dapat membuka Pilihan Folder: %s', 'Notis',
    'Sila pilih fail dahulu', 'Pengesahan',
    'Adakah anda pasti mahu menukar atribut fail yang dipilih?',
    'Adakah anda pasti mahu %s fail yang dipilih?', 'Selesai',
    '%d fail berjaya diubah\n%d gagal', 'Berjaya',
    'Atribut %d fail berjaya diubah',
    '%s digunakan pada %d fail\n%d gagal',
    '%s berjaya digunakan pada %d fail',
    '%d folder, %d fail', '%d fail sistem', 'Semasa: %s',
    'sembunyikan', 'tunjuk', 'tetap baca sahaja', 'buang baca sahaja',
    'Alat Windows ringan untuk melihat dan menukar atribut tersembunyi, sistem, baca sahaja dan arkib bagi fail dan folder.',
)

DATA['ko-KR'] = row(
    '파일 속성 도구 v2.0', '파일 속성 도구 정보',
    '폴더:', '찾아보기', '새로고침', '시스템 파일 표시', '폴더 옵션 열기',
    '파일 목록', '이름', '크기', '형식', '특성', '수정한 날짜', '폴더', '파일',
    '파일 특성', '읽기 전용 (R)', '숨김 (H)', '시스템 (S)', '보관 (A)',
    '특성 적용', '선택 취소', '빠른 작업:', '숨기기', '표시',
    '읽기 전용으로 설정', '읽기 전용 해제',
    '팁: 폴더를 두 번 클릭하면 열립니다',
    '시스템 파일은 빨간색으로 표시됩니다', '준비', '폴더 선택', '오류',
    '폴더가 없습니다: %s', '권한 오류', '이 폴더에 접근할 권한이 없습니다',
    '폴더를 불러오는 중 오류: %s', '파일 특성을 읽을 수 없습니다: %s',
    '폴더 옵션을 열 수 없습니다: %s', '알림', '먼저 파일을 선택하세요', '확인',
    '선택한 파일의 특성을 변경하시겠습니까?',
    '선택한 파일을 %s하시겠습니까?', '완료',
    '%d개 파일 변경 성공\n%d개 실패', '성공', '%d개 파일의 특성을 변경했습니다',
    '%s을 %d개 파일에 적용\n%d개 실패', '%s을 %d개 파일에 적용 성공',
    '폴더 %d개, 파일 %d개', '시스템 파일 %d개', '현재: %s',
    '숨기기', '표시', '읽기 전용으로 설정', '읽기 전용 해제',
    '파일과 폴더의 숨김·시스템·읽기 전용·보관 특성을 보고 변경하는 가벼운 Windows 도구입니다.',
)

DATA['it-IT'] = row(
    'Strumento attributi file v2.0', 'Informazioni su Strumento attributi file',
    'Cartella:', 'Sfoglia', 'Aggiorna', 'Mostra file di sistema',
    'Apri opzioni cartella', 'Elenco file', 'Nome', 'Dimensione', 'Tipo',
    'Attributi', 'Modificato il', 'Cartella', 'File', 'Attributi file',
    'Sola lettura (R)', 'Nascosto (H)', 'Sistema (S)', 'Archivio (A)',
    'Applica attributi', 'Annulla selezione', 'Azioni rapide:',
    'Nascondi', 'Mostra', 'Imposta sola lettura', 'Rimuovi sola lettura',
    'Suggerimento: fai doppio clic su una cartella per entrare',
    'I file di sistema sono mostrati in rosso', 'Pronto', 'Seleziona cartella',
    'Errore', 'La cartella non esiste: %s', 'Errore di autorizzazione',
    'Non hai il permesso di accedere a questa cartella',
    'Errore durante il caricamento della cartella: %s',
    'Impossibile leggere gli attributi del file: %s',
    'Impossibile aprire le opzioni cartella: %s', 'Avviso',
    'Seleziona prima un file', 'Conferma',
    'Vuoi davvero modificare gli attributi dei file selezionati?',
    'Vuoi davvero %s i file selezionati?', 'Completato',
    '%d file modificati correttamente\n%d non riusciti', 'Riuscito',
    'Attributi di %d file modificati correttamente',
    '%s applicato a %d file\n%d non riusciti',
    '%s applicato correttamente a %d file',
    '%d cartelle, %d file', '%d file di sistema', 'Corrente: %s',
    'nascondi', 'mostra', 'imposta sola lettura', 'rimuovi sola lettura',
    'Un leggero strumento Windows per visualizzare e modificare gli attributi nascosto, sistema, sola lettura e archivio di file e cartelle.',
)

NL = row(
    'Bestandskenmerken-tool v2.0', 'Over Bestandskenmerken-tool',
    'Map:', 'Bladeren', 'Vernieuwen', 'Systeembestanden tonen',
    'Mapopties openen', 'Bestandenlijst', 'Naam', 'Grootte', 'Type',
    'Kenmerken', 'Gewijzigd', 'Map', 'Bestand', 'Bestandskenmerken',
    'Alleen-lezen (R)', 'Verborgen (H)', 'Systeem (S)', 'Archief (A)',
    'Kenmerken toepassen', 'Selectie opheffen', 'Snelle acties:',
    'Verbergen', 'Tonen', 'Alleen-lezen instellen', 'Alleen-lezen opheffen',
    'Tip: dubbelklik op een map om deze te openen',
    'Systeembestanden worden rood weergegeven', 'Gereed', 'Map selecteren',
    'Fout', 'Map bestaat niet: %s', 'Toestemmingsfout',
    'Geen toegang tot deze map', 'Fout bij laden van de map: %s',
    'Kan bestandskenmerken niet lezen: %s', 'Kan mapopties niet openen: %s',
    'Hint', 'Selecteer eerst een bestand', 'Bevestigen',
    'Weet u zeker dat u de kenmerken van de geselecteerde bestanden wilt wijzigen?',
    'Weet u zeker dat u de geselecteerde bestanden wilt %s?', 'Gereed',
    '%d bestand(en) gewijzigd\n%d mislukt', 'Geslaagd',
    'Kenmerken van %d bestand(en) gewijzigd',
    '%s toegepast op %d bestand(en)\n%d mislukt',
    '%s toegepast op %d bestand(en)',
    '%d mappen, %d bestanden', '%d systeembestanden', 'Huidig: %s',
    'verbergen', 'tonen', 'alleen-lezen instellen', 'alleen-lezen opheffen',
    'Een lichte Windows-tool om de kenmerken verborgen, systeem, alleen-lezen en archief van bestanden en mappen te bekijken en te wijzigen.',
)
DATA['nl-NL'] = NL
DATA['nl-BE'] = dict(NL)

DATA['vi-VN'] = row(
    'Công cụ thuộc tính tệp v2.0', 'Giới thiệu về Công cụ thuộc tính tệp',
    'Thư mục:', 'Duyệt', 'Làm mới', 'Hiện tệp hệ thống', 'Mở tùy chọn thư mục',
    'Danh sách tệp', 'Tên', 'Kích thước', 'Loại', 'Thuộc tính', 'Sửa đổi',
    'Thư mục', 'Tệp', 'Thuộc tính tệp', 'Chỉ đọc (R)', 'Ẩn (H)',
    'Hệ thống (S)', 'Lưu trữ (A)', 'Áp dụng thuộc tính', 'Bỏ chọn',
    'Thao tác nhanh:', 'Ẩn', 'Hiện', 'Đặt chỉ đọc', 'Bỏ chỉ đọc',
    'Mẹo: nhấp đúp vào thư mục để vào', 'Tệp hệ thống được hiển thị màu đỏ',
    'Sẵn sàng', 'Chọn thư mục', 'Lỗi', 'Thư mục không tồn tại: %s',
    'Lỗi quyền', 'Bạn không có quyền truy cập thư mục này',
    'Lỗi khi tải thư mục: %s', 'Không thể đọc thuộc tính tệp: %s',
    'Không thể mở tùy chọn thư mục: %s', 'Lưu ý', 'Vui lòng chọn tệp trước',
    'Xác nhận', 'Bạn có chắc muốn thay đổi thuộc tính của các tệp đã chọn?',
    'Bạn có chắc muốn %s các tệp đã chọn?', 'Hoàn tất',
    '%d tệp đã thay đổi thành công\n%d thất bại', 'Thành công',
    'Thuộc tính của %d tệp đã thay đổi thành công',
    '%s đã áp dụng cho %d tệp\n%d thất bại',
    '%s đã áp dụng thành công cho %d tệp',
    '%d thư mục, %d tệp', '%d tệp hệ thống', 'Hiện tại: %s',
    'ẩn', 'hiện', 'đặt chỉ đọc', 'bỏ chỉ đọc',
    'Công cụ Windows nhẹ để xem và thay đổi các thuộc tính ẩn, hệ thống, chỉ đọc và lưu trữ của tệp và thư mục.',
)

DATA['pl-PL'] = row(
    'Narzędzie atrybutów plików v2.0', 'O narzędziu atrybutów plików',
    'Katalog:', 'Przeglądaj', 'Odśwież', 'Pokaż pliki systemowe',
    'Otwórz opcje folderów', 'Lista plików', 'Nazwa', 'Rozmiar', 'Typ',
    'Atrybuty', 'Zmodyfikowano', 'Folder', 'Plik', 'Atrybuty pliku',
    'Tylko do odczytu (R)', 'Ukryty (H)', 'Systemowy (S)', 'Archiwalny (A)',
    'Zastosuj atrybuty', 'Wyczyść zaznaczenie', 'Szybkie akcje:',
    'Ukryj', 'Pokaż', 'Ustaw tylko do odczytu', 'Usuń tylko do odczytu',
    'Wskazówka: kliknij dwukrotnie folder, aby wejść',
    'Pliki systemowe są wyświetlane na czerwono', 'Gotowe', 'Wybierz katalog',
    'Błąd', 'Katalog nie istnieje: %s', 'Błąd uprawnień',
    'Brak uprawnień do tego katalogu', 'Błąd wczytywania katalogu: %s',
    'Nie można odczytać atrybutów pliku: %s',
    'Nie można otworzyć opcji folderów: %s', 'Informacja',
    'Najpierw wybierz plik', 'Potwierdzenie',
    'Czy na pewno chcesz zmienić atrybuty wybranych plików?',
    'Czy na pewno chcesz %s wybrane pliki?', 'Ukończono',
    '%d plików zmodyfikowano pomyślnie\n%d nie powiodło się', 'Sukces',
    'Atrybuty %d plików zmodyfikowano pomyślnie',
    '%s zastosowano do %d plików\n%d nie powiodło się',
    '%s zastosowano pomyślnie do %d plików',
    '%d folderów, %d plików', '%d plików systemowych', 'Bieżący: %s',
    'ukryj', 'pokaż', 'ustaw tylko do odczytu', 'usuń tylko do odczytu',
    'Lekkie narzędzie Windows do wyświetlania i zmiany atrybutów ukryty, systemowy, tylko do odczytu i archiwalny plików i folderów.',
)

EXPECTED_TAGS = [
    'zh-CN', 'zh-TW', 'en-US', 'en-GB', 'es-ES', 'es-419', 'pt-PT', 'pt-BR',
    'fr-FR', 'fr-CA', 'de-DE', 'de-CH', 'ja-JP', 'ru-RU', 'ar-SA', 'id-ID',
    'ms-MY', 'ko-KR', 'it-IT', 'nl-NL', 'nl-BE', 'vi-VN', 'pl-PL',
]

FALLBACK = {
    'zh-Hans': 'zh-CN', 'zh-Hant': 'zh-TW', 'zh': 'zh-CN',
    'en': 'en-US', 'es-MX': 'es-419', 'es-419': 'es-419',
    'pt': 'pt-BR', 'fr': 'fr-FR', 'de': 'de-DE', 'de-AT': 'de-DE',
    'ja': 'ja-JP', 'ru': 'ru-RU', 'ar': 'ar-SA', 'id': 'id-ID', 'ms': 'ms-MY',
    'ko': 'ko-KR', 'it': 'it-IT', 'nl': 'nl-NL', 'vi': 'vi-VN', 'pl': 'pl-PL',
}


def placeholders(s):
    return tuple(re.findall(r'%[ds]', s))


def build():
    assert list(DATA.keys()) == EXPECTED_TAGS, (
        '语言表顺序/数量不符', list(DATA.keys()))

    meta_path = os.path.join(ROOT, 'FileAttrTool', 'locales.json')
    with open(meta_path, encoding='utf-8') as f:
        v1 = {e['tag']: e for e in json.load(f)}
    assert all(t in v1 for t in EXPECTED_TAGS)

    out = []
    for tag in EXPECTED_TAGS:
        entry = {k: v1[tag][k] for k in META_KEYS}
        values = dict(DATA[tag])
        if tag == 'de-CH':  # 瑞士高地德语用 ss 代替 ß
            values = {k: v.replace('ß', 'ss') for k, v in values.items()}
        entry.update(values)
        out.append(entry)

    # 统一小写键（normalize_tag 会 lower），并补齐所有标签的小写精确命中
    FALLBACK.update({k.lower(): v for k, v in FALLBACK.items()})
    for tag in EXPECTED_TAGS:
        FALLBACK.setdefault(tag.lower(), tag)

    base = out[0]
    for e in out:
        assert set(e) == set(base), (e['tag'], set(base) ^ set(e))
        for k in APP_KEYS:
            assert placeholders(e[k]) == placeholders(base[k]), (
                e['tag'], k, placeholders(e[k]), placeholders(base[k]))
        if e['tag'] == 'de-CH':
            assert 'ß' not in json.dumps(e, ensure_ascii=False), 'de-CH 残留 ß'

    # locales.json
    with open(os.path.join(HERE, 'locales.json'), 'w', encoding='utf-8') as f:
        json.dump(out, f, ensure_ascii=False, indent=2)
        f.write('\n')

    # locales.py（供主程序 import）
    with open(os.path.join(HERE, 'locales.py'), 'w', encoding='utf-8') as f:
        f.write('# 由 gen_locales.py 自动生成，请勿手工编辑。\n')
        f.write('AUTHOR = %r\nREPO_URL = %r\n\n' % (AUTHOR, REPO_URL))
        f.write('LOCALES = ' + pprint.pformat(
            {e['tag']: e for e in out}, width=110, sort_dicts=False) + '\n\n')
        f.write('TAGS = ' + pprint.pformat(EXPECTED_TAGS, width=110) + '\n\n')
        f.write('FALLBACK = ' + pprint.pformat(FALLBACK, width=110, sort_dicts=False) + '\n')

    # PyInstaller version.txt：23 个语言块，作者与仓库链接写入全部变体
    tables, translations = [], []
    for e in out:
        lang_id = int(e['lcid'], 16)
        translations.extend([lang_id, 1200])
        q = repr
        tables.append(
            "      StringTable(\n"
            "        %s,\n"
            "        [StringStruct('CompanyName', %s),\n"
            "         StringStruct('FileDescription', %s),\n"
            "         StringStruct('FileVersion', '2.0.0.0'),\n"
            "         StringStruct('InternalName', 'FileAttrTool_v2'),\n"
            "         StringStruct('LegalCopyright', %s),\n"
            "         StringStruct('OriginalFilename', 'FileAttrTool_v2_new.exe'),\n"
            "         StringStruct('ProductName', %s),\n"
            "         StringStruct('ProductVersion', '2.0.0.0'),\n"
            "         StringStruct('Comments', %s),\n"
            "         StringStruct('PrivateBuild', %s)]\n"
            "      )" % (q(e['lcid'] + '04b0'), q(AUTHOR), q(e['title']),
                         q(AUTHOR), q(e['title']), q(REPO_URL), q(REPO_URL)))
    version_src = (
        "# 由 gen_locales.py 自动生成，请勿手工编辑。\n"
        "VSVersionInfo(\n"
        "  ffi=FixedFileInfo(\n"
        "    filevers=(2, 0, 0, 0),\n"
        "    prodvers=(2, 0, 0, 0),\n"
        "    mask=0x3f,\n"
        "    flags=0x0,\n"
        "    OS=0x40004,\n"
        "    fileType=0x1,\n"
        "    subtype=0x0,\n"
        "    date=(0, 0)\n"
        "  ),\n"
        "  kids=[\n"
        "    StringFileInfo([\n" + ',\n'.join(tables) + "\n    ]),\n"
        "    VarFileInfo([VarStruct('Translation', " + repr(translations) + ")])\n"
        "  ]\n"
        ")\n"
    )
    with open(os.path.join(HERE, 'version.txt'), 'w', encoding='utf-8') as f:
        f.write(version_src)

    print('OK: %d locales, %d fields each -> locales.json / locales.py / version.txt'
          % (len(out), len(out[0])))


if __name__ == '__main__':
    build()
