#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""为 FileAttrTool v2 (C++ 目录浏览版) 生成 Locales.h 与 fileattr_v2_version.rc。

- 通用字段（菜单/关于/字体/LCID）复用 FileAttrTool/locales.json（23 语言）。
- v2 专有字段（目录/按钮/列头/消息）在下方 V2 表中逐语言翻译。
- 校验：23 语言字段齐全、占位符序列一致、de-CH 无 ß。
所有宽字符串以 \\uXXXX 转义输出，避免编译器字符集问题。
"""
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
BASE_JSON = os.path.join(HERE, '..', 'FileAttrTool', 'locales.json')
AUTHOR = 'Xuanhhx'
REPO = 'https://github.com/xuanhhx/fileattrtool'
VERSION = '2, 0, 0, 0'
VERSION_STR = '2.0.0.0'

# 复用的通用字段（来自 locales.json）
COMMON = ['menu_lang', 'menu_auto', 'menu_about', 'a_author', 'a_repo', 'a_ok', 'a_desc']

# v2 专有字段顺序
V2_FIELDS = [
    'title', 'dir_label', 'btn_browse', 'btn_refresh', 'chk_showsys', 'btn_foldopt',
    'grp_filelist', 'col_name', 'col_size', 'col_type', 'col_attr', 'col_mtime',
    'grp_attr', 'chk_ro', 'chk_hidden', 'chk_system', 'chk_archive',
    'btn_apply', 'btn_clear', 'lbl_shortcut', 'btn_hide', 'btn_unhide', 'btn_ro', 'btn_unro',
    'tip1', 'tip2', 'status_ready', 'type_folder', 'type_file', 'sel_dir',
    'err_title', 'err_dir_missing', 'err_foldopt', 'msg_no_select', 'msg_hint',
    'q_status', 'q_status_sys', 'q_status_cur', 'q_confirm_apply', 'q_apply_fail',
    'q_apply_ok', 'msg_confirm', 'msg_done', 'msg_success',
    'act_hide', 'act_unhide', 'act_ro', 'act_unro',
    'q_confirm_action', 'q_act_ok', 'q_act_fail',
]

# 占位符序列检查表（%s/%d 出现顺序）
FMT_FIELDS = {
    'err_dir_missing': ['s'],
    'q_status': ['d', 'd'],
    'q_status_sys': ['d'],
    'q_status_cur': ['s'],
    'q_apply_fail': ['d', 'd'],
    'q_apply_ok': ['d'],
    'q_confirm_action': ['s'],
    'q_act_ok': ['s', 'd'],
    'q_act_fail': ['s', 'd', 'd'],
}

V2 = {
    'zh-CN': dict(title='文件属性工具 v2.0',dir_label='目录:',btn_browse='浏览',btn_refresh='刷新',chk_showsys='显示系统文件',btn_foldopt='打开文件夹选项',grp_filelist='文件列表',col_name='文件名',col_size='大小',col_type='类型',col_attr='属性',col_mtime='修改时间',grp_attr='文件属性',chk_ro='只读 (R)',chk_hidden='隐藏 (H)',chk_system='系统 (S)',chk_archive='存档 (A)',btn_apply='应用属性',btn_clear='取消选择',lbl_shortcut='快捷操作:',btn_hide='设为隐藏',btn_unhide='取消隐藏',btn_ro='设为只读',btn_unro='取消只读',tip1='提示：双击文件夹进入',tip2='系统文件以红色显示',status_ready='就绪',type_folder='文件夹',type_file='文件',sel_dir='选择目录',err_title='错误',err_dir_missing='目录不存在: %s',err_foldopt='无法打开文件夹选项',msg_no_select='请先选择文件',msg_hint='提示',q_status='%d 个文件夹, %d 个文件',q_status_sys=' | %d 个系统文件',q_status_cur=' | 当前: %s',q_confirm_apply='确定要修改所选文件的属性吗？',q_apply_fail='成功修改 %d 个文件\n失败 %d 个文件',q_apply_ok='已成功修改 %d 个文件的属性',msg_confirm='确认',msg_done='完成',msg_success='成功',act_hide='隐藏',act_unhide='取消隐藏',act_ro='设为只读',act_unro='取消只读',q_confirm_action='确定要对所选文件执行「%s」吗？',q_act_ok='「%s」已成功应用于 %d 个文件',q_act_fail='「%s」：成功 %d 个文件，失败 %d 个文件'),
    'zh-TW': dict(title='檔案屬性工具 v2.0',dir_label='目錄:',btn_browse='瀏覽',btn_refresh='重新整理',chk_showsys='顯示系統檔案',btn_foldopt='開啟資料夾選項',grp_filelist='檔案列表',col_name='檔名',col_size='大小',col_type='類型',col_attr='屬性',col_mtime='修改時間',grp_attr='檔案屬性',chk_ro='唯讀 (R)',chk_hidden='隱藏 (H)',chk_system='系統 (S)',chk_archive='封存 (A)',btn_apply='套用屬性',btn_clear='取消選取',lbl_shortcut='快速操作:',btn_hide='設為隱藏',btn_unhide='取消隱藏',btn_ro='設為唯讀',btn_unro='取消唯讀',tip1='提示：按兩下資料夾進入',tip2='系統檔案以紅色顯示',status_ready='就緒',type_folder='資料夾',type_file='檔案',sel_dir='選擇目錄',err_title='錯誤',err_dir_missing='目錄不存在: %s',err_foldopt='無法開啟資料夾選項',msg_no_select='請先選取檔案',msg_hint='提示',q_status='%d 個資料夾, %d 個檔案',q_status_sys=' | %d 個系統檔案',q_status_cur=' | 目前: %s',q_confirm_apply='確定要修改所選檔案的屬性嗎？',q_apply_fail='成功修改 %d 個檔案\n失敗 %d 個檔案',q_apply_ok='已成功修改 %d 個檔案的屬性',msg_confirm='確認',msg_done='完成',msg_success='成功',act_hide='隱藏',act_unhide='取消隱藏',act_ro='設為唯讀',act_unro='取消唯讀',q_confirm_action='確定要對所選檔案執行「%s」嗎？',q_act_ok='「%s」已成功套用於 %d 個檔案',q_act_fail='「%s」：成功 %d 個檔案，失敗 %d 個檔案'),
    'en-US': dict(title='File Attribute Tool v2.0',dir_label='Directory:',btn_browse='Browse',btn_refresh='Refresh',chk_showsys='Show system files',btn_foldopt='Open Folder Options',grp_filelist='File List',col_name='Name',col_size='Size',col_type='Type',col_attr='Attributes',col_mtime='Modified',grp_attr='File Attributes',chk_ro='Read-only (R)',chk_hidden='Hidden (H)',chk_system='System (S)',chk_archive='Archive (A)',btn_apply='Apply Attributes',btn_clear='Clear Selection',lbl_shortcut='Quick Actions:',btn_hide='Hide',btn_unhide='Unhide',btn_ro='Set Read-only',btn_unro='Remove Read-only',tip1='Tip: Double-click a folder to enter',tip2='System files shown in red',status_ready='Ready',type_folder='Folder',type_file='File',sel_dir='Select Directory',err_title='Error',err_dir_missing='Directory does not exist: %s',err_foldopt='Cannot open Folder Options',msg_no_select='Please select a file first',msg_hint='Tip',q_status='%d folders, %d files',q_status_sys=' | %d system files',q_status_cur=' | Current: %s',q_confirm_apply='Modify attributes of the selected files?',q_apply_fail='Modified %d files successfully\n%d files failed',q_apply_ok='Successfully modified attributes of %d files',msg_confirm='Confirm',msg_done='Done',msg_success='Success',act_hide='Hide',act_unhide='Unhide',act_ro='Set read-only',act_unro='Remove read-only',q_confirm_action='Apply "%s" to the selected files?',q_act_ok='Successfully applied "%s" to %d files',q_act_fail='"%s": succeeded on %d files, failed on %d files'),
    'en-GB': dict(title='File Attribute Tool v2.0',dir_label='Directory:',btn_browse='Browse',btn_refresh='Refresh',chk_showsys='Show system files',btn_foldopt='Open Folder Options',grp_filelist='File List',col_name='Name',col_size='Size',col_type='Type',col_attr='Attributes',col_mtime='Modified',grp_attr='File Attributes',chk_ro='Read-only (R)',chk_hidden='Hidden (H)',chk_system='System (S)',chk_archive='Archive (A)',btn_apply='Apply Attributes',btn_clear='Clear Selection',lbl_shortcut='Quick Actions:',btn_hide='Hide',btn_unhide='Unhide',btn_ro='Set Read-only',btn_unro='Remove Read-only',tip1='Tip: Double-click a folder to enter',tip2='System files shown in red',status_ready='Ready',type_folder='Folder',type_file='File',sel_dir='Select Directory',err_title='Error',err_dir_missing='Directory does not exist: %s',err_foldopt='Cannot open Folder Options',msg_no_select='Please select a file first',msg_hint='Tip',q_status='%d folders, %d files',q_status_sys=' | %d system files',q_status_cur=' | Current: %s',q_confirm_apply='Modify attributes of the selected files?',q_apply_fail='Modified %d files successfully\n%d files failed',q_apply_ok='Successfully modified attributes of %d files',msg_confirm='Confirm',msg_done='Done',msg_success='Success',act_hide='Hide',act_unhide='Unhide',act_ro='Set read-only',act_unro='Remove read-only',q_confirm_action='Apply "%s" to the selected files?',q_act_ok='Successfully applied "%s" to %d files',q_act_fail='"%s": succeeded on %d files, failed on %d files'),
    'es-ES': dict(title='Herramienta de atributos de archivos v2.0',dir_label='Directorio:',btn_browse='Examinar',btn_refresh='Actualizar',chk_showsys='Mostrar archivos del sistema',btn_foldopt='Abrir opciones de carpeta',grp_filelist='Lista de archivos',col_name='Nombre',col_size='Tamaño',col_type='Tipo',col_attr='Atributos',col_mtime='Modificado',grp_attr='Atributos del archivo',chk_ro='Solo lectura (R)',chk_hidden='Oculto (H)',chk_system='Sistema (S)',chk_archive='Archivo (A)',btn_apply='Aplicar atributos',btn_clear='Borrar selección',lbl_shortcut='Acciones rápidas:',btn_hide='Ocultar',btn_unhide='Mostrar',btn_ro='Establecer solo lectura',btn_unro='Quitar solo lectura',tip1='Consejo: haga doble clic en una carpeta para entrar',tip2='Los archivos del sistema se muestran en rojo',status_ready='Listo',type_folder='Carpeta',type_file='Archivo',sel_dir='Seleccionar directorio',err_title='Error',err_dir_missing='El directorio no existe: %s',err_foldopt='No se pueden abrir las opciones de carpeta',msg_no_select='Seleccione primero un archivo',msg_hint='Consejo',q_status='%d carpetas, %d archivos',q_status_sys=' | %d archivos del sistema',q_status_cur=' | Actual: %s',q_confirm_apply='¿Modificar los atributos de los archivos seleccionados?',q_apply_fail='Se modificaron %d archivos correctamente\n%d archivos fallaron',q_apply_ok='Se modificaron correctamente los atributos de %d archivos',msg_confirm='Confirmar',msg_done='Completado',msg_success='Correcto',act_hide='Ocultar',act_unhide='Mostrar',act_ro='Establecer solo lectura',act_unro='Quitar solo lectura',q_confirm_action='¿Aplicar "%s" a los archivos seleccionados?',q_act_ok='"%s" aplicado correctamente a %d archivos',q_act_fail='"%s": correctos %d, fallidos %d'),
    'es-419': dict(title='Herramienta de atributos de archivos v2.0',dir_label='Directorio:',btn_browse='Examinar',btn_refresh='Actualizar',chk_showsys='Mostrar archivos del sistema',btn_foldopt='Abrir opciones de carpeta',grp_filelist='Lista de archivos',col_name='Nombre',col_size='Tamaño',col_type='Tipo',col_attr='Atributos',col_mtime='Modificado',grp_attr='Atributos del archivo',chk_ro='Solo lectura (R)',chk_hidden='Oculto (H)',chk_system='Sistema (S)',chk_archive='Archivo (A)',btn_apply='Aplicar atributos',btn_clear='Borrar selección',lbl_shortcut='Acciones rápidas:',btn_hide='Ocultar',btn_unhide='Mostrar',btn_ro='Establecer solo lectura',btn_unro='Quitar solo lectura',tip1='Consejo: haz doble clic en una carpeta para entrar',tip2='Los archivos del sistema se muestran en rojo',status_ready='Listo',type_folder='Carpeta',type_file='Archivo',sel_dir='Seleccionar directorio',err_title='Error',err_dir_missing='El directorio no existe: %s',err_foldopt='No se pueden abrir las opciones de carpeta',msg_no_select='Selecciona primero un archivo',msg_hint='Consejo',q_status='%d carpetas, %d archivos',q_status_sys=' | %d archivos del sistema',q_status_cur=' | Actual: %s',q_confirm_apply='¿Modificar los atributos de los archivos seleccionados?',q_apply_fail='Se modificaron %d archivos correctamente\n%d archivos fallaron',q_apply_ok='Se modificaron correctamente los atributos de %d archivos',msg_confirm='Confirmar',msg_done='Completado',msg_success='Correcto',act_hide='Ocultar',act_unhide='Mostrar',act_ro='Establecer solo lectura',act_unro='Quitar solo lectura',q_confirm_action='¿Aplicar "%s" a los archivos seleccionados?',q_act_ok='"%s" aplicado correctamente a %d archivos',q_act_fail='"%s": correctos %d, fallidos %d'),
    'pt-PT': dict(title='Ferramenta de Atributos de Ficheiros v2.0',dir_label='Diretório:',btn_browse='Procurar',btn_refresh='Atualizar',chk_showsys='Mostrar ficheiros do sistema',btn_foldopt='Abrir Opções de Pastas',grp_filelist='Lista de Ficheiros',col_name='Nome',col_size='Tamanho',col_type='Tipo',col_attr='Atributos',col_mtime='Modificado',grp_attr='Atributos do Ficheiro',chk_ro='Só leitura (R)',chk_hidden='Oculto (H)',chk_system='Sistema (S)',chk_archive='Arquivo (A)',btn_apply='Aplicar Atributos',btn_clear='Limpar Seleção',lbl_shortcut='Ações Rápidas:',btn_hide='Ocultar',btn_unhide='Mostrar',btn_ro='Definir Só Leitura',btn_unro='Remover Só Leitura',tip1='Dica: faça duplo clique numa pasta para entrar',tip2='Os ficheiros do sistema aparecem a vermelho',status_ready='Pronto',type_folder='Pasta',type_file='Ficheiro',sel_dir='Selecionar Diretório',err_title='Erro',err_dir_missing='O diretório não existe: %s',err_foldopt='Não é possível abrir as Opções de Pastas',msg_no_select='Selecione primeiro um ficheiro',msg_hint='Dica',q_status='%d pastas, %d ficheiros',q_status_sys=' | %d ficheiros do sistema',q_status_cur=' | Atual: %s',q_confirm_apply='Modificar os atributos dos ficheiros selecionados?',q_apply_fail='Modificados %d ficheiros com sucesso\n%d ficheiros falharam',q_apply_ok='Atributos de %d ficheiros modificados com sucesso',msg_confirm='Confirmar',msg_done='Concluído',msg_success='Êxito',act_hide='Ocultar',act_unhide='Mostrar',act_ro='Definir só leitura',act_unro='Remover só leitura',q_confirm_action='Aplicar "%s" aos ficheiros selecionados?',q_act_ok='"%s" aplicado com sucesso a %d ficheiros',q_act_fail='"%s": sucesso em %d, falha em %d'),
    'pt-BR': dict(title='Ferramenta de Atributos de Arquivos v2.0',dir_label='Diretório:',btn_browse='Procurar',btn_refresh='Atualizar',chk_showsys='Mostrar arquivos do sistema',btn_foldopt='Abrir Opções de Pasta',grp_filelist='Lista de Arquivos',col_name='Nome',col_size='Tamanho',col_type='Tipo',col_attr='Atributos',col_mtime='Modificado',grp_attr='Atributos do Arquivo',chk_ro='Somente leitura (R)',chk_hidden='Oculto (H)',chk_system='Sistema (S)',chk_archive='Arquivo (A)',btn_apply='Aplicar Atributos',btn_clear='Limpar Seleção',lbl_shortcut='Ações Rápidas:',btn_hide='Ocultar',btn_unhide='Exibir',btn_ro='Definir Somente Leitura',btn_unro='Remover Somente Leitura',tip1='Dica: clique duas vezes numa pasta para entrar',tip2='Arquivos do sistema aparecem em vermelho',status_ready='Pronto',type_folder='Pasta',type_file='Arquivo',sel_dir='Selecionar Diretório',err_title='Erro',err_dir_missing='O diretório não existe: %s',err_foldopt='Não foi possível abrir as Opções de Pasta',msg_no_select='Selecione primeiro um arquivo',msg_hint='Dica',q_status='%d pastas, %d arquivos',q_status_sys=' | %d arquivos do sistema',q_status_cur=' | Atual: %s',q_confirm_apply='Modificar os atributos dos arquivos selecionados?',q_apply_fail='Modificados %d arquivos com sucesso\n%d arquivos falharam',q_apply_ok='Atributos de %d arquivos modificados com sucesso',msg_confirm='Confirmar',msg_done='Concluído',msg_success='Sucesso',act_hide='Ocultar',act_unhide='Exibir',act_ro='Definir somente leitura',act_unro='Remover somente leitura',q_confirm_action='Aplicar "%s" aos arquivos selecionados?',q_act_ok='"%s" aplicado com sucesso a %d arquivos',q_act_fail='"%s": sucesso em %d, falha em %d'),
    'fr-FR': dict(title="Outil des attributs de fichiers v2.0",dir_label='Dossier :',btn_browse='Parcourir',btn_refresh='Actualiser',chk_showsys='Afficher les fichiers système',btn_foldopt='Ouvrir les options des dossiers',grp_filelist='Liste des fichiers',col_name='Nom',col_size='Taille',col_type='Type',col_attr='Attributs',col_mtime='Modifié le',grp_attr='Attributs du fichier',chk_ro='Lecture seule (R)',chk_hidden='Masqué (H)',chk_system='Système (S)',chk_archive='Archive (A)',btn_apply='Appliquer les attributs',btn_clear='Effacer la sélection',lbl_shortcut='Actions rapides :',btn_hide='Masquer',btn_unhide='Afficher',btn_ro='Définir lecture seule',btn_unro='Retirer lecture seule',tip1='Astuce : double-cliquez sur un dossier pour y entrer',tip2='Les fichiers système apparaissent en rouge',status_ready='Prêt',type_folder='Dossier',type_file='Fichier',sel_dir='Sélectionner un dossier',err_title='Erreur',err_dir_missing="Le dossier n'existe pas : %s",err_foldopt="Impossible d'ouvrir les options des dossiers",msg_no_select="Veuillez d'abord sélectionner un fichier",msg_hint='Astuce',q_status='%d dossiers, %d fichiers',q_status_sys=' | %d fichiers système',q_status_cur=' | Actuel : %s',q_confirm_apply='Modifier les attributs des fichiers sélectionnés ?',q_apply_fail='%d fichiers modifiés avec succès\n%d fichiers en échec',q_apply_ok='Attributs de %d fichiers modifiés avec succès',msg_confirm='Confirmer',msg_done='Terminé',msg_success='Succès',act_hide='Masquer',act_unhide='Afficher',act_ro='Définir lecture seule',act_unro='Retirer lecture seule',q_confirm_action='Appliquer « %s » aux fichiers sélectionnés ?',q_act_ok='« %s » appliqué avec succès à %d fichiers',q_act_fail='« %s » : réussi sur %d, échec sur %d'),
    'fr-CA': dict(title="Outil des attributs de fichiers v2.0",dir_label='Dossier :',btn_browse='Parcourir',btn_refresh='Actualiser',chk_showsys='Afficher les fichiers système',btn_foldopt='Ouvrir les options des dossiers',grp_filelist='Liste des fichiers',col_name='Nom',col_size='Taille',col_type='Type',col_attr='Attributs',col_mtime='Modifié le',grp_attr='Attributs du fichier',chk_ro='Lecture seule (R)',chk_hidden='Masqué (H)',chk_system='Système (S)',chk_archive='Archive (A)',btn_apply='Appliquer les attributs',btn_clear='Effacer la sélection',lbl_shortcut='Actions rapides :',btn_hide='Masquer',btn_unhide='Afficher',btn_ro='Définir lecture seule',btn_unro='Retirer lecture seule',tip1='Astuce : double-cliquez sur un dossier pour y entrer',tip2='Les fichiers système apparaissent en rouge',status_ready='Prêt',type_folder='Dossier',type_file='Fichier',sel_dir='Sélectionner un dossier',err_title='Erreur',err_dir_missing="Le dossier n'existe pas : %s",err_foldopt="Impossible d'ouvrir les options des dossiers",msg_no_select="Veuillez d'abord sélectionner un fichier",msg_hint='Astuce',q_status='%d dossiers, %d fichiers',q_status_sys=' | %d fichiers système',q_status_cur=' | Actuel : %s',q_confirm_apply='Modifier les attributs des fichiers sélectionnés ?',q_apply_fail='%d fichiers modifiés avec succès\n%d fichiers en échec',q_apply_ok='Attributs de %d fichiers modifiés avec succès',msg_confirm='Confirmer',msg_done='Terminé',msg_success='Succès',act_hide='Masquer',act_unhide='Afficher',act_ro='Définir lecture seule',act_unro='Retirer lecture seule',q_confirm_action='Appliquer « %s » aux fichiers sélectionnés ?',q_act_ok='« %s » appliqué avec succès à %d fichiers',q_act_fail='« %s » : réussi sur %d, échec sur %d'),
    'de-DE': dict(title='Dateiattribut-Werkzeug v2.0',dir_label='Verzeichnis:',btn_browse='Durchsuchen',btn_refresh='Aktualisieren',chk_showsys='Systemdateien anzeigen',btn_foldopt='Ordneroptionen öffnen',grp_filelist='Dateiliste',col_name='Name',col_size='Größe',col_type='Typ',col_attr='Attribute',col_mtime='Geändert',grp_attr='Dateiattribute',chk_ro='Schreibgeschützt (R)',chk_hidden='Versteckt (H)',chk_system='System (S)',chk_archive='Archiv (A)',btn_apply='Attribute anwenden',btn_clear='Auswahl aufheben',lbl_shortcut='Schnellaktionen:',btn_hide='Verbergen',btn_unhide='Einblenden',btn_ro='Schreibschutz setzen',btn_unro='Schreibschutz aufheben',tip1='Tipp: Doppelklick auf einen Ordner zum Öffnen',tip2='Systemdateien werden rot angezeigt',status_ready='Bereit',type_folder='Ordner',type_file='Datei',sel_dir='Verzeichnis auswählen',err_title='Fehler',err_dir_missing='Verzeichnis existiert nicht: %s',err_foldopt='Ordneroptionen konnten nicht geöffnet werden',msg_no_select='Bitte zuerst eine Datei auswählen',msg_hint='Tipp',q_status='%d Ordner, %d Dateien',q_status_sys=' | %d Systemdateien',q_status_cur=' | Aktuell: %s',q_confirm_apply='Attribute der ausgewählten Dateien ändern?',q_apply_fail='%d Dateien erfolgreich geändert\n%d Dateien fehlgeschlagen',q_apply_ok='Attribute von %d Dateien erfolgreich geändert',msg_confirm='Bestätigen',msg_done='Fertig',msg_success='Erfolg',act_hide='Verbergen',act_unhide='Einblenden',act_ro='Schreibschutz setzen',act_unro='Schreibschutz aufheben',q_confirm_action='"%s" auf die ausgewählten Dateien anwenden?',q_act_ok='"%s" erfolgreich auf %d Dateien angewendet',q_act_fail='"%s": bei %d erfolgreich, bei %d fehlgeschlagen'),
    'ja-JP': dict(title='ファイル属性ツール v2.0',dir_label='ディレクトリ:',btn_browse='参照',btn_refresh='更新',chk_showsys='システムファイルを表示',btn_foldopt='フォルダーオプションを開く',grp_filelist='ファイル一覧',col_name='名前',col_size='サイズ',col_type='種類',col_attr='属性',col_mtime='更新日時',grp_attr='ファイルの属性',chk_ro='読み取り専用 (R)',chk_hidden='隠しファイル (H)',chk_system='システム (S)',chk_archive='アーカイブ (A)',btn_apply='属性を適用',btn_clear='選択を解除',lbl_shortcut='クイック操作:',btn_hide='非表示にする',btn_unhide='表示する',btn_ro='読み取り専用にする',btn_unro='読み取り専用を解除',tip1='ヒント: フォルダーをダブルクリックして開く',tip2='システムファイルは赤色で表示されます',status_ready='準備完了',type_folder='フォルダー',type_file='ファイル',sel_dir='ディレクトリを選択',err_title='エラー',err_dir_missing='ディレクトリが存在しません: %s',err_foldopt='フォルダーオプションを開けません',msg_no_select='先にファイルを選択してください',msg_hint='ヒント',q_status='%d 個のフォルダー, %d 個のファイル',q_status_sys=' | %d 個のシステムファイル',q_status_cur=' | 現在: %s',q_confirm_apply='選択したファイルの属性を変更しますか?',q_apply_fail='%d 個のファイルを変更しました\n%d 個は失敗しました',q_apply_ok='%d 個のファイルの属性を変更しました',msg_confirm='確認',msg_done='完了',msg_success='成功',act_hide='非表示',act_unhide='表示',act_ro='読み取り専用設定',act_unro='読み取り専用解除',q_confirm_action='選択したファイルに「%s」を適用しますか?',q_act_ok='「%s」を %d 個のファイルに適用しました',q_act_fail='「%s」: 成功 %d 個, 失敗 %d 個'),
    'ru-RU': dict(title='Средство просмотра атрибутов файлов v2.0',dir_label='Каталог:',btn_browse='Обзор',btn_refresh='Обновить',chk_showsys='Показывать системные файлы',btn_foldopt='Открыть параметры папок',grp_filelist='Список файлов',col_name='Имя',col_size='Размер',col_type='Тип',col_attr='Атрибуты',col_mtime='Изменён',grp_attr='Атрибуты файла',chk_ro='Только для чтения (R)',chk_hidden='Скрытый (H)',chk_system='Системный (S)',chk_archive='Архивный (A)',btn_apply='Применить атрибуты',btn_clear='Снять выделение',lbl_shortcut='Быстрые действия:',btn_hide='Скрыть',btn_unhide='Показать',btn_ro='Установить блокировку',btn_unro='Снять блокировку',tip1='Совет: дважды щёлкните по папке, чтобы войти',tip2='Системные файлы выделены красным',status_ready='Готово',type_folder='Папка',type_file='Файл',sel_dir='Выберите каталог',err_title='Ошибка',err_dir_missing='Каталог не существует: %s',err_foldopt='Не удалось открыть параметры папок',msg_no_select='Сначала выберите файл',msg_hint='Совет',q_status='Папок: %d, файлов: %d',q_status_sys=' | Системных файлов: %d',q_status_cur=' | Текущий: %s',q_confirm_apply='Изменить атрибуты выбранных файлов?',q_apply_fail='Изменено файлов: %d\nОшибок: %d',q_apply_ok='Атрибуты %d файлов изменены',msg_confirm='Подтверждение',msg_done='Готово',msg_success='Успех',act_hide='Скрыть',act_unhide='Показать',act_ro='Блокировка',act_unro='Снять блокировку',q_confirm_action='Применить «%s» к выбранным файлам?',q_act_ok='«%s» применено к %d файлам',q_act_fail='«%s»: успешно %d, ошибок %d'),
    'ar-SA': dict(title='أداة خصائص الملفات v2.0',dir_label='المجلد:',btn_browse='استعراض',btn_refresh='تحديث',chk_showsys='إظهار ملفات النظام',btn_foldopt='فتح خيارات المجلد',grp_filelist='قائمة الملفات',col_name='الاسم',col_size='الحجم',col_type='النوع',col_attr='الخصائص',col_mtime='آخر تعديل',grp_attr='خصائص الملف',chk_ro='للقراءة فقط (R)',chk_hidden='مخفي (H)',chk_system='نظام (S)',chk_archive='أرشيف (A)',btn_apply='تطبيق الخصائص',btn_clear='إلغاء التحديد',lbl_shortcut='إجراءات سريعة:',btn_hide='إخفاء',btn_unhide='إظهار',btn_ro='تعيين للقراءة فقط',btn_unro='إزالة القراءة فقط',tip1='تلميح: انقر مرتين على المجلد للدخول',tip2='تظهر ملفات النظام باللون الأحمر',status_ready='جاهز',type_folder='مجلد',type_file='ملف',sel_dir='اختر مجلدًا',err_title='خطأ',err_dir_missing='المجلد غير موجود: %s',err_foldopt='تعذر فتح خيارات المجلد',msg_no_select='يرجى تحديد ملف أولاً',msg_hint='تلميح',q_status='%d مجلدات، %d ملفات',q_status_sys=' | %d ملفات نظام',q_status_cur=' | الحالي: %s',q_confirm_apply='هل تريد تغيير خصائص الملفات المحددة؟',q_apply_fail='تم تعديل %d ملفًا بنجاح\nفشل %d ملفًا',q_apply_ok='تم تعديل خصائص %d ملفًا بنجاح',msg_confirm='تأكيد',msg_done='تم',msg_success='نجاح',act_hide='إخفاء',act_unhide='إظهار',act_ro='للقراءة فقط',act_unro='إزالة القراءة فقط',q_confirm_action='تطبيق «%s» على الملفات المحددة؟',q_act_ok='تم تطبيق «%s» على %d ملفًا بنجاح',q_act_fail='«%s»: نجح %d، فشل %d'),
    'id-ID': dict(title='Alat Atribut Berkas v2.0',dir_label='Direktori:',btn_browse='Jelajah',btn_refresh='Muat ulang',chk_showsys='Tampilkan berkas sistem',btn_foldopt='Buka Opsi Folder',grp_filelist='Daftar Berkas',col_name='Nama',col_size='Ukuran',col_type='Jenis',col_attr='Atribut',col_mtime='Diubah',grp_attr='Atribut Berkas',chk_ro='Hanya baca (R)',chk_hidden='Tersembunyi (H)',chk_system='Sistem (S)',chk_archive='Arsip (A)',btn_apply='Terapkan Atribut',btn_clear='Hapus Pilihan',lbl_shortcut='Tindakan Cepat:',btn_hide='Sembunyikan',btn_unhide='Tampilkan',btn_ro='Jadikan Hanya Baca',btn_unro='Hapus Hanya Baca',tip1='Tips: klik dua kali folder untuk masuk',tip2='Berkas sistem ditampilkan berwarna merah',status_ready='Siap',type_folder='Folder',type_file='Berkas',sel_dir='Pilih Direktori',err_title='Kesalahan',err_dir_missing='Direktori tidak ada: %s',err_foldopt='Tidak dapat membuka Opsi Folder',msg_no_select='Silakan pilih berkas terlebih dahulu',msg_hint='Tips',q_status='%d folder, %d berkas',q_status_sys=' | %d berkas sistem',q_status_cur=' | Saat ini: %s',q_confirm_apply='Ubah atribut berkas yang dipilih?',q_apply_fail='%d berkas berhasil diubah\n%d berkas gagal',q_apply_ok='Atribut %d berkas berhasil diubah',msg_confirm='Konfirmasi',msg_done='Selesai',msg_success='Berhasil',act_hide='Sembunyikan',act_unhide='Tampilkan',act_ro='Hanya baca',act_unro='Hapus hanya baca',q_confirm_action='Terapkan "%s" pada berkas yang dipilih?',q_act_ok='"%s" berhasil diterapkan pada %d berkas',q_act_fail='"%s": berhasil %d, gagal %d'),
    'ms-MY': dict(title='Alat Atribut Fail v2.0',dir_label='Direktori:',btn_browse='Semak imbas',btn_refresh='Muat semula',chk_showsys='Tunjukkan fail sistem',btn_foldopt='Buka Pilihan Folder',grp_filelist='Senarai Fail',col_name='Nama',col_size='Saiz',col_type='Jenis',col_attr='Atribut',col_mtime='Diubah',grp_attr='Atribut Fail',chk_ro='Baca sahaja (R)',chk_hidden='Tersembunyi (H)',chk_system='Sistem (S)',chk_archive='Arkib (A)',btn_apply='Guna Atribut',btn_clear='Kosongkan Pilihan',lbl_shortcut='Tindakan Pantas:',btn_hide='Sembunyikan',btn_unhide='Tunjukkan',btn_ro='Jadikan Baca Sahaja',btn_unro='Buang Baca Sahaja',tip1='Petua: klik dua kali folder untuk masuk',tip2='Fail sistem dipaparkan dengan warna merah',status_ready='Sedia',type_folder='Folder',type_file='Fail',sel_dir='Pilih Direktori',err_title='Ralat',err_dir_missing='Direktori tidak wujud: %s',err_foldopt='Tidak dapat membuka Pilihan Folder',msg_no_select='Sila pilih fail terlebih dahulu',msg_hint='Petua',q_status='%d folder, %d fail',q_status_sys=' | %d fail sistem',q_status_cur=' | Semasa: %s',q_confirm_apply='Ubah atribut fail yang dipilih?',q_apply_fail='%d fail berjaya diubah\n%d fail gagal',q_apply_ok='Atribut %d fail berjaya diubah',msg_confirm='Sahkan',msg_done='Siap',msg_success='Berjaya',act_hide='Sembunyikan',act_unhide='Tunjukkan',act_ro='Baca sahaja',act_unro='Buang baca sahaja',q_confirm_action='Guna "%s" pada fail yang dipilih?',q_act_ok='"%s" berjaya diguna pada %d fail',q_act_fail='"%s": berjaya %d, gagal %d'),
    'ko-KR': dict(title='파일 특성 도구 v2.0',dir_label='디렉터리:',btn_browse='찾아보기',btn_refresh='새로 고침',chk_showsys='시스템 파일 표시',btn_foldopt='폴더 옵션 열기',grp_filelist='파일 목록',col_name='이름',col_size='크기',col_type='형식',col_attr='특성',col_mtime='수정한 날짜',grp_attr='파일 특성',chk_ro='읽기 전용 (R)',chk_hidden='숨김 (H)',chk_system='시스템 (S)',chk_archive='보관 (A)',btn_apply='특성 적용',btn_clear='선택 취소',lbl_shortcut='빠른 작업:',btn_hide='숨기기',btn_unhide='표시',btn_ro='읽기 전용으로 설정',btn_unro='읽기 전용 해제',tip1='팁: 폴더를 두 번 클릭하여 들어가기',tip2='시스템 파일은 빨간색으로 표시됩니다',status_ready='준비',type_folder='폴더',type_file='파일',sel_dir='디렉터리 선택',err_title='오류',err_dir_missing='디렉터리가 존재하지 않습니다: %s',err_foldopt='폴더 옵션을 열 수 없습니다',msg_no_select='먼저 파일을 선택하세요',msg_hint='팁',q_status='폴더 %d개, 파일 %d개',q_status_sys=' | 시스템 파일 %d개',q_status_cur=' | 현재: %s',q_confirm_apply='선택한 파일의 특성을 변경하시겠습니까?',q_apply_fail='%d개 파일 변경 성공\n%d개 실패',q_apply_ok='%d개 파일의 특성을 변경했습니다',msg_confirm='확인',msg_done='완료',msg_success='성공',act_hide='숨기기',act_unhide='표시',act_ro='읽기 전용',act_unro='읽기 전용 해제',q_confirm_action='선택한 파일에 "%s"을(를) 적용하시겠습니까?',q_act_ok='"%s"을(를) %d개 파일에 적용했습니다',q_act_fail='"%s": 성공 %d개, 실패 %d개'),
    'it-IT': dict(title='Strumento attributi file v2.0',dir_label='Cartella:',btn_browse='Sfoglia',btn_refresh='Aggiorna',chk_showsys='Mostra file di sistema',btn_foldopt='Apri opzioni cartella',grp_filelist='Elenco file',col_name='Nome',col_size='Dimensione',col_type='Tipo',col_attr='Attributi',col_mtime='Modificato',grp_attr='Attributi del file',chk_ro='Sola lettura (R)',chk_hidden='Nascosto (H)',chk_system='Sistema (S)',chk_archive='Archivio (A)',btn_apply='Applica attributi',btn_clear='Cancella selezione',lbl_shortcut='Azioni rapide:',btn_hide='Nascondi',btn_unhide='Mostra',btn_ro='Imposta sola lettura',btn_unro='Rimuovi sola lettura',tip1='Suggerimento: fai doppio clic su una cartella per entrare',tip2='I file di sistema sono mostrati in rosso',status_ready='Pronto',type_folder='Cartella',type_file='File',sel_dir='Seleziona cartella',err_title='Errore',err_dir_missing='La cartella non esiste: %s',err_foldopt='Impossibile aprire le opzioni della cartella',msg_no_select='Seleziona prima un file',msg_hint='Suggerimento',q_status='%d cartelle, %d file',q_status_sys=' | %d file di sistema',q_status_cur=' | Corrente: %s',q_confirm_apply='Modificare gli attributi dei file selezionati?',q_apply_fail='%d file modificati correttamente\n%d file non riusciti',q_apply_ok='Attributi di %d file modificati correttamente',msg_confirm='Conferma',msg_done='Completato',msg_success='Operazione riuscita',act_hide='Nascondi',act_unhide='Mostra',act_ro='Sola lettura',act_unro='Rimuovi sola lettura',q_confirm_action='Applicare "%s" ai file selezionati?',q_act_ok='"%s" applicato correttamente a %d file',q_act_fail='"%s": riusciti %d, falliti %d'),
    'nl-NL': dict(title='Bestandseigenschappen-tool v2.0',dir_label='Map:',btn_browse='Bladeren',btn_refresh='Vernieuwen',chk_showsys='Systeembestanden weergeven',btn_foldopt='Mapopties openen',grp_filelist='Bestandslijst',col_name='Naam',col_size='Grootte',col_type='Type',col_attr='Kenmerken',col_mtime='Gewijzigd',grp_attr='Bestandskenmerken',chk_ro='Alleen-lezen (R)',chk_hidden='Verborgen (H)',chk_system='Systeem (S)',chk_archive='Archief (A)',btn_apply='Kenmerken toepassen',btn_clear='Selectie wissen',lbl_shortcut='Snelacties:',btn_hide='Verbergen',btn_unhide='Weergeven',btn_ro='Alleen-lezen instellen',btn_unro='Alleen-lezen opheffen',tip1='Tip: dubbelklik op een map om binnen te gaan',tip2='Systeembestanden worden rood weergegeven',status_ready='Gereed',type_folder='Map',type_file='Bestand',sel_dir='Selecteer een map',err_title='Fout',err_dir_missing='Map bestaat niet: %s',err_foldopt='Kan mapopties niet openen',msg_no_select='Selecteer eerst een bestand',msg_hint='Tip',q_status='%d mappen, %d bestanden',q_status_sys=' | %d systeembestanden',q_status_cur=' | Huidig: %s',q_confirm_apply='Kenmerken van geselecteerde bestanden wijzigen?',q_apply_fail='%d bestanden gewijzigd\n%d bestanden mislukt',q_apply_ok='Kenmerken van %d bestanden gewijzigd',msg_confirm='Bevestigen',msg_done='Voltooid',msg_success='Geslaagd',act_hide='Verbergen',act_unhide='Weergeven',act_ro='Alleen-lezen',act_unro='Alleen-lezen opheffen',q_confirm_action='"%s" toepassen op geselecteerde bestanden?',q_act_ok='"%s" toegepast op %d bestanden',q_act_fail='"%s": %d geslaagd, %d mislukt'),
    'nl-BE': dict(title='Bestandseigenschappen-tool v2.0',dir_label='Map:',btn_browse='Bladeren',btn_refresh='Vernieuwen',chk_showsys='Systeembestanden weergeven',btn_foldopt='Mapopties openen',grp_filelist='Bestandslijst',col_name='Naam',col_size='Grootte',col_type='Type',col_attr='Kenmerken',col_mtime='Gewijzigd',grp_attr='Bestandskenmerken',chk_ro='Alleen-lezen (R)',chk_hidden='Verborgen (H)',chk_system='Systeem (S)',chk_archive='Archief (A)',btn_apply='Kenmerken toepassen',btn_clear='Selectie wissen',lbl_shortcut='Snelacties:',btn_hide='Verbergen',btn_unhide='Weergeven',btn_ro='Alleen-lezen instellen',btn_unro='Alleen-lezen opheffen',tip1='Tip: dubbelklik op een map om binnen te gaan',tip2='Systeembestanden worden rood weergegeven',status_ready='Gereed',type_folder='Map',type_file='Bestand',sel_dir='Selecteer een map',err_title='Fout',err_dir_missing='Map bestaat niet: %s',err_foldopt='Kan mapopties niet openen',msg_no_select='Selecteer eerst een bestand',msg_hint='Tip',q_status='%d mappen, %d bestanden',q_status_sys=' | %d systeembestanden',q_status_cur=' | Huidig: %s',q_confirm_apply='Kenmerken van geselecteerde bestanden wijzigen?',q_apply_fail='%d bestanden gewijzigd\n%d bestanden mislukt',q_apply_ok='Kenmerken van %d bestanden gewijzigd',msg_confirm='Bevestigen',msg_done='Voltooid',msg_success='Geslaagd',act_hide='Verbergen',act_unhide='Weergeven',act_ro='Alleen-lezen',act_unro='Alleen-lezen opheffen',q_confirm_action='"%s" toepassen op geselecteerde bestanden?',q_act_ok='"%s" toegepast op %d bestanden',q_act_fail='"%s": %d geslaagd, %d mislukt'),
    'vi-VN': dict(title='Công cụ thuộc tính tệp v2.0',dir_label='Thư mục:',btn_browse='Duyệt',btn_refresh='Làm mới',chk_showsys='Hiện tệp hệ thống',btn_foldopt='Mở Tùy chọn thư mục',grp_filelist='Danh sách tệp',col_name='Tên',col_size='Kích thước',col_type='Loại',col_attr='Thuộc tính',col_mtime='Sửa đổi',grp_attr='Thuộc tính tệp',chk_ro='Chỉ đọc (R)',chk_hidden='Ẩn (H)',chk_system='Hệ thống (S)',chk_archive='Lưu trữ (A)',btn_apply='Áp dụng thuộc tính',btn_clear='Xóa lựa chọn',lbl_shortcut='Thao tác nhanh:',btn_hide='Ẩn',btn_unhide='Hiện',btn_ro='Đặt chỉ đọc',btn_unro='Bỏ chỉ đọc',tip1='Mẹo: nhấp đúp vào thư mục để vào',tip2='Tệp hệ thống hiển thị màu đỏ',status_ready='Sẵn sàng',type_folder='Thư mục',type_file='Tệp',sel_dir='Chọn thư mục',err_title='Lỗi',err_dir_missing='Thư mục không tồn tại: %s',err_foldopt='Không thể mở Tùy chọn thư mục',msg_no_select='Vui lòng chọn tệp trước',msg_hint='Mẹo',q_status='%d thư mục, %d tệp',q_status_sys=' | %d tệp hệ thống',q_status_cur=' | Hiện tại: %s',q_confirm_apply='Thay đổi thuộc tính các tệp đã chọn?',q_apply_fail='Đã đổi %d tệp\n%d tệp thất bại',q_apply_ok='Đã đổi thuộc tính của %d tệp',msg_confirm='Xác nhận',msg_done='Hoàn tất',msg_success='Thành công',act_hide='Ẩn',act_unhide='Hiện',act_ro='Chỉ đọc',act_unro='Bỏ chỉ đọc',q_confirm_action='Áp dụng "%s" cho các tệp đã chọn?',q_act_ok='Đã áp dụng "%s" cho %d tệp',q_act_fail='"%s": thành công %d, thất bại %d'),
    'pl-PL': dict(title='Narzędzie atrybutów plików v2.0',dir_label='Katalog:',btn_browse='Przeglądaj',btn_refresh='Odśwież',chk_showsys='Pokaż pliki systemowe',btn_foldopt='Otwórz opcje folderów',grp_filelist='Lista plików',col_name='Nazwa',col_size='Rozmiar',col_type='Typ',col_attr='Atrybuty',col_mtime='Zmodyfikowano',grp_attr='Atrybuty pliku',chk_ro='Tylko do odczytu (R)',chk_hidden='Ukryty (H)',chk_system='Systemowy (S)',chk_archive='Archiwum (A)',btn_apply='Zastosuj atrybuty',btn_clear='Wyczyść zaznaczenie',lbl_shortcut='Szybkie akcje:',btn_hide='Ukryj',btn_unhide='Pokaż',btn_ro='Ustaw tylko do odczytu',btn_unro='Usuń tylko do odczytu',tip1='Wskazówka: kliknij dwukrotnie folder, aby wejść',tip2='Pliki systemowe są wyświetlane na czerwono',status_ready='Gotowe',type_folder='Folder',type_file='Plik',sel_dir='Wybierz katalog',err_title='Błąd',err_dir_missing='Katalog nie istnieje: %s',err_foldopt='Nie można otworzyć opcji folderów',msg_no_select='Najpierw wybierz plik',msg_hint='Wskazówka',q_status='%d folderów, %d plików',q_status_sys=' | %d plików systemowych',q_status_cur=' | Bieżący: %s',q_confirm_apply='Zmienić atrybuty wybranych plików?',q_apply_fail='Zmieniono %d plików\n%d plików nie udało się',q_apply_ok='Atrybuty %d plików zmienione',msg_confirm='Potwierdzenie',msg_done='Gotowe',msg_success='Sukces',act_hide='Ukryj',act_unhide='Pokaż',act_ro='Tylko do odczytu',act_unro='Usuń tylko do odczytu',q_confirm_action='Zastosować "%s" do wybranych plików?',q_act_ok='"%s" zastosowano do %d plików',q_act_fail='"%s": %d udanych, %d nieudanych'),
}

# de-CH 由 de-DE 派生，ß -> ss
V2['de-CH'] = {k: v.replace('ß', 'ss').replace('ẞ', 'SS') for k, v in V2['de-DE'].items()}


def placeholders(s):
    return re.findall(r'%([sd])', s)


def validate():
    base = json.load(open(BASE_JSON, encoding='utf-8'))
    tags = [x['tag'] for x in base]
    assert len(tags) == 23, f'期望 23 语言，实际 {len(tags)}'
    assert set(tags) == set(V2.keys()), f'语言不一致: 缺 {set(tags)-set(V2.keys())} 多 {set(V2.keys())-set(tags)}'
    for tag in tags:
        row = V2[tag]
        missing = [f for f in V2_FIELDS if f not in row]
        assert not missing, f'{tag} 缺字段: {missing}'
        for f, want in FMT_FIELDS.items():
            got = placeholders(row[f])
            assert got == want, f'{tag}.{f} 占位符错: {got} != {want} ({row[f]!r})'
    assert 'ß' not in json.dumps(V2['de-CH'], ensure_ascii=False), 'de-CH 仍含 ß'
    print('校验通过：23 语言 × %d 字段，占位符一致，de-CH 无 ß' % len(V2_FIELDS))
    return base


def wlit(s):
    out = ['L"']
    for ch in s:
        o = ord(ch)
        if ch == '\\':
            out.append('\\\\')
        elif ch == '"':
            out.append('\\"')
        elif ch == '\n':
            out.append('\\n')
        elif 0x20 <= o <= 0x7E:
            out.append(ch)
        elif o <= 0xFFFF:
            out.append('\\u%04X' % o)
        else:
            o -= 0x10000
            out.append('\\u%04X\\u%04X' % (0xD800 + (o >> 10), 0xDC00 + (o & 0x3FF)))
    out.append('"')
    return ''.join(out)


def rc_str(s):
    return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'


def gen_header(base):
    tags = [x['tag'] for x in base]
    meta = {x['tag']: x for x in base}
    all_fields = ['tag', 'name', 'font', 'lcid', 'rtl'] + COMMON + V2_FIELDS
    lines = [
        '#pragma once',
        '// Auto-generated by gen_sources.py - do not edit',
        '#include <windows.h>',
        '',
        'struct LocaleInfo {',
        '    LPCWSTR tag, name, font;',
        '    WORD lcid;',
        '    BOOL rtl;',
        '    LPCWSTR ' + ', '.join(COMMON + V2_FIELDS) + ';',
        '};',
        '',
        'static const LocaleInfo g_locales[] = {',
    ]
    for tag in tags:
        m = meta[tag]
        lcid = m['lcid']
        lcid = lcid if isinstance(lcid, int) else int(lcid, 16)
        row = V2[tag]
        vals = [wlit(tag), wlit(m['name']), wlit(m['font']), '0x%04X' % lcid,
                'TRUE' if m['rtl'] else 'FALSE']
        for f in COMMON:
            vals.append(wlit(m.get(f, '')))
        for f in V2_FIELDS:
            vals.append(wlit(row[f]))
        lines.append('    { ' + ', '.join(vals) + ' },')
    lines += [
        '};',
        'static const int g_localeCount = sizeof(g_locales) / sizeof(g_locales[0]);',
        '#define APP_AUTHOR ' + wlit(AUTHOR),
        '#define APP_REPO ' + wlit(REPO),
        '',
    ]
    out = os.path.join(HERE, 'Locales.h')
    open(out, 'w', encoding='utf-8', newline='\n').write('\n'.join(lines))
    print('生成:', out)


def gen_rc(base):
    tags = [x['tag'] for x in base]
    meta = {x['tag']: x for x in base}
    lines = [
        '#pragma code_page(65001)',
        '#include <winver.h>',
        '',
        'VS_VERSION_INFO VERSIONINFO',
        ' FILEVERSION %s' % VERSION,
        ' PRODUCTVERSION %s' % VERSION,
        ' FILEFLAGSMASK 0x3fL',
        ' FILEFLAGS 0x0L',
        ' FILEOS 0x40004L',
        ' FILETYPE 0x1L',
        ' FILESUBTYPE 0x0L',
        'BEGIN',
        '    BLOCK "StringFileInfo"',
        '    BEGIN',
    ]
    seen = set()
    blocks = 0
    for tag in tags:
        m = meta[tag]
        lcid = m['lcid']
        lcid = lcid if isinstance(lcid, int) else int(lcid, 16)
        key = '%04x' % lcid
        if key in seen:  # es-ES/es-419 同为 0x0c0a，版本块去重
            continue
        seen.add(key)
        blocks += 1
        desc = V2[tag]['title']
        lines += [
            '        BLOCK "%s04b0"' % key,
            '        BEGIN',
            '            VALUE "CompanyName", ' + rc_str(AUTHOR),
            '            VALUE "FileDescription", ' + rc_str(desc),
            '            VALUE "FileVersion", ' + rc_str(VERSION_STR),
            '            VALUE "InternalName", "FileAttrToolV2"',
            '            VALUE "LegalCopyright", ' + rc_str('Copyright (C) ' + AUTHOR),
            '            VALUE "OriginalFilename", "FileAttrTool_v2_cpp.exe"',
            '            VALUE "ProductName", ' + rc_str('FileAttrTool v2'),
            '            VALUE "ProductVersion", ' + rc_str(VERSION_STR),
            '            VALUE "Author", ' + rc_str(AUTHOR),
            '            VALUE "Comments", ' + rc_str(REPO),
            '            VALUE "PrivateBuild", ' + rc_str(REPO),
            '        END',
        ]
    lines += [
        '    END',
        '    BLOCK "VarFileInfo"',
        '    BEGIN',
        '        VALUE "Translation", 0x0804, 1200, 0x0409, 1200, 0x0407, 1200, 0x0411, 1200, 0x0419, 1200, 0x0401, 1200',
        '    END',
        'END',
        '',
    ]
    out = os.path.join(HERE, 'fileattr_v2_version.rc')
    open(out, 'w', encoding='utf-8', newline='\n').write('\n'.join(lines))
    print('生成:', out, '(%d 组版本语言块)' % blocks)


if __name__ == '__main__':
    base = validate()
    gen_header(base)
    gen_rc(base)
