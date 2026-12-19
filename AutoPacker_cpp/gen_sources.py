#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""AutoPacker 多语言数据：23 个 BCP 47 语言/地区变体。
生成 Locales.h（供 C++ 内嵌）与 locales.json（便于维护）。
所有宽字符串以 \\uXXXX 转义输出，避免源码字符集依赖。
"""
import json
import os

HERE = os.path.dirname(os.path.abspath(__file__))
AUTHOR = 'Xuanhhx'
REPO = 'https://github.com/xuanhhx/autopacker'

# 元数据字段 + 65 个可本地化字段
META = ['tag', 'lcid', 'name', 'rtl', 'font']
FIELDS = [
    'title', 'menu_lang', 'menu_auto',
    'grp_paths', 'lbl_src', 'browse', 'lbl_dst',
    'grp_mode', 'rb_timed', 'lbl_y', 'lbl_mo', 'lbl_d', 'lbl_h', 'lbl_mi', 'lbl_s',
    'ck_repeat', 'rb_countdown', 'lbl_cd_h', 'lbl_cd_m', 'lbl_cd_s',
    'grp_run', 'ck_autostart', 'btn_start', 'btn_stop', 'btn_now',
    'st_ready', 'st_running', 'grp_log',
    'err_src_invalid', 'err_dst_empty', 'err_month', 'err_day_range', 'err_time_range',
    'err_time_past', 'err_cd_zero', 'confirm_close', 'err_window',
    'log_fail_paths', 'log_start', 'log_done', 'log_stats', 'log_fail_prefix', 'log_fail_unknown',
    'log_task_started', 'log_auto_restore_timed', 'log_auto_restore_cd',
    'log_stopped_manual', 'log_stopped', 'log_trigger', 'log_repeat_next', 'log_finished',
    'log_day_adjust', 'log_reg_fail', 'log_autostart_on', 'log_autostart_off',
    'log_auto_launched', 'log_no_restore', 'log_skip_file',
    'err_src_missing', 'err_dst_not_set', 'err_zip_create', 'err_zip_write',
    'err_reg_open', 'err_reg_write', 'err_reg_delete',
]
assert len(FIELDS) == 65, len(FIELDS)

# 额外的浏览菜单字段：源路径可选「文件」或「文件夹」
EXTRA_FIELDS = ['pick_file', 'pick_folder']
# 顺序必须与 DATA 一致
PICK_LABELS = {
    'zh-CN': ('选择文件...', '选择文件夹...'),
    'zh-TW': ('選擇檔案...', '選擇資料夾...'),
    'en-US': ('File...', 'Folder...'),
    'en-GB': ('File...', 'Folder...'),
    'es-ES': ('Archivo...', 'Carpeta...'),
    'es-419': ('Archivo...', 'Carpeta...'),
    'pt-PT': ('Ficheiro...', 'Pasta...'),
    'pt-BR': ('Arquivo...', 'Pasta...'),
    'fr-FR': ('Fichier...', 'Dossier...'),
    'fr-CA': ('Fichier...', 'Dossier...'),
    'de-DE': ('Datei...', 'Ordner...'),
    'de-CH': ('Datei...', 'Ordner...'),
    'ja-JP': ('ファイル...', 'フォルダー...'),
    'ru-RU': ('Файл...', 'Папка...'),
    'ar-SA': ('تحديد ملف...', 'تحديد مجلد...'),
    'id-ID': ('File...', 'Folder...'),
    'ms-MY': ('Fail...', 'Folder...'),
    'ko-KR': ('파일...', '폴더...'),
    'it-IT': ('File...', 'Cartella...'),
    'nl-NL': ('Bestand...', 'Map...'),
    'nl-BE': ('Bestand...', 'Map...'),
    'vi-VN': ('Tệp...', 'Thư mục...'),
    'pl-PL': ('Plik...', 'Folder...'),
}

# 每个语言：tag, lcid, name, rtl, font, [65 个翻译]
DATA = [
    # ---------------- 1. 简体中文 ----------------
    ('zh-CN', '0804', '简体中文 (zh-CN)', 0, 'Microsoft YaHei UI', [
        'AutoPacker 自动打包工具', '语言', '跟随系统',
        '打包设置', '源文件夹:', '浏览...', '保存到:',
        '触发方式', '定时触发（指定日期时间）', '年', '月', '日', '时', '分', '秒',
        '每天同一时刻重复', '倒计时触发', '小时', '分钟', '秒',
        '运行', '开机自动启动（系统启动后自动运行并恢复任务）', '启动任务', '停止任务', '立即打包一次',
        '就绪 — 请设置后点击“启动任务”', '任务运行中 — 距下次打包 %02d:%02d:%02d （%s）', '日志',
        '请选择有效的源文件夹', '请选择 ZIP 保存的目标文件夹', '月份必须在 1~12 之间',
        '%d年%d月只有 %d 天，请将“日”调整为 1~%d', '时/分/秒超出有效范围',
        '设定时间已过，请选择将来的时间', '倒计时必须大于 0 秒',
        '任务正在运行，关闭窗口将终止任务（可改为最小化窗口保持运行）。\n确定退出？', '窗口创建失败',
        '打包失败: 源文件夹或目标文件夹未设置', '开始打包: ', '打包完成: %s',
        '共 %d 个文件，原始 %.2f MB -> 压缩包 %.2f MB', '打包失败: ', '打包失败: 未知错误',
        '任务已启动，触发时间: %s', '已自动恢复上次的定时任务', '已按保存的倒计时设置自动恢复任务',
        '任务已手动停止', '任务已停止', '到达触发时间，执行打包任务 ...',
        '每天重复模式：下次触发 %s', '任务已执行完毕（一次性任务已停止）',
        '%d年%d月只有 %d 天，日期已自动调整为 %d 日', '注册表写入失败: %s',
        '开机自启动已开启', '开机自启动已关闭', '程序由开机自启动拉起',
        '未找到可恢复的有效任务', '跳过无法读取的文件: ',
        '源文件夹不存在: ', '未指定目标文件夹', '无法创建 ZIP: ', '写入 ZIP 失败: ',
        '无法打开注册表 Run 键', '注册表写入失败', '注册表删除失败',
    ]),
    # ---------------- 2. 繁体中文 ----------------
    ('zh-TW', '0404', '繁體中文 (zh-TW)', 0, 'Microsoft YaHei UI', [
        'AutoPacker 自動打包工具', '語言', '跟隨系統',
        '打包設定', '來源資料夾:', '瀏覽...', '儲存至:',
        '觸發方式', '定時觸發（指定日期時間）', '年', '月', '日', '時', '分', '秒',
        '每天同一時刻重複', '倒數計時觸發', '小時', '分鐘', '秒',
        '執行', '開機自動啟動（系統啟動後自動執行並還原工作）', '啟動工作', '停止工作', '立即打包一次',
        '就緒 — 請設定後點擊「啟動工作」', '工作執行中 — 距下次打包 %02d:%02d:%02d （%s）', '記錄',
        '請選擇有效的來源資料夾', '請選擇 ZIP 儲存的目標資料夾', '月份必須在 1~12 之間',
        '%d年%d月只有 %d 天，請將「日」調整為 1~%d', '時/分/秒超出有效範圍',
        '設定時間已過，請選擇未來的時間', '倒數計時必須大於 0 秒',
        '工作正在執行，關閉視窗將終止工作（可改為最小化視窗保持執行）。\n確定退出？', '視窗建立失敗',
        '打包失敗: 來源或目標資料夾未設定', '開始打包: ', '打包完成: %s',
        '共 %d 個檔案，原始 %.2f MB -> 壓縮檔 %.2f MB', '打包失敗: ', '打包失敗: 未知錯誤',
        '工作已啟動，觸發時間: %s', '已自動還原上次的定時工作', '已按儲存的倒數計時設定自動還原工作',
        '工作已手動停止', '工作已停止', '到達觸發時間，執行打包工作 ...',
        '每天重複模式：下次觸發 %s', '工作已執行完畢（一次性工作已停止）',
        '%d年%d月只有 %d 天，日期已自動調整為 %d 日', '登錄檔寫入失敗: %s',
        '開機自動啟動已開啟', '開機自動啟動已關閉', '程式由開機自動啟動拉起',
        '找不到可還原的有效工作', '略過無法讀取的檔案: ',
        '來源資料夾不存在: ', '未指定目標資料夾', '無法建立 ZIP: ', '寫入 ZIP 失敗: ',
        '無法開啟登錄檔 Run 機碼', '登錄檔寫入失敗', '登錄檔刪除失敗',
    ]),
    # ---------------- 3. 美式英语 ----------------
    ('en-US', '0409', 'English (United States) (en-US)', 0, 'Segoe UI', [
        'AutoPacker', 'Language', 'Follow system',
        'Packaging', 'Source folder:', 'Browse...', 'Save to:',
        'Trigger', 'Scheduled trigger (date & time)', 'Year', 'Month', 'Day', 'Hour', 'Min', 'Sec',
        'Repeat daily at the same time', 'Countdown trigger', 'Hours', 'Minutes', 'Seconds',
        'Run', 'Start at boot (auto-run and restore task)', 'Start task', 'Stop task', 'Pack now',
        'Ready — configure and click "Start task"', 'Running — next pack in %02d:%02d:%02d (%s)', 'Log',
        'Please select a valid source folder', 'Please select a ZIP destination folder',
        'Month must be between 1 and 12', '%d/%02d has only %d days; set Day to 1-%d',
        'Hour/minute/second out of range', 'The set time is in the past; choose a future time',
        'Countdown must be greater than 0 seconds',
        'A task is running. Closing will stop it (minimize to keep it running).\nExit anyway?',
        'Failed to create window', 'Pack failed: source or destination folder not set',
        'Packing: ', 'Packed: %s', '%d files, original %.2f MB -> archive %.2f MB',
        'Pack failed: ', 'Pack failed: unknown error', 'Task started, trigger time: %s',
        'Restored the previous scheduled task', 'Restored the task using the saved countdown',
        'Task stopped manually', 'Task stopped', 'Trigger time reached, packing ...',
        'Daily repeat: next trigger %s', 'Task finished (one-time task stopped)',
        '%d/%02d has only %d days; Day adjusted to %d', 'Registry write failed: %s',
        'Auto-start enabled', 'Auto-start disabled', 'Launched by auto-start',
        'No valid task to restore', 'Skipped unreadable file: ', 'Source folder does not exist: ',
        'Destination folder not specified', 'Failed to create ZIP: ', 'Failed to write ZIP: ',
        'Failed to open the Run registry key', 'Failed to write registry', 'Failed to delete registry value',
    ]),
    # ---------------- 4. 英式英语 ----------------
    ('en-GB', '0809', 'English (United Kingdom) (en-GB)', 0, 'Segoe UI', [
        'AutoPacker', 'Language', 'Follow system',
        'Packaging', 'Source folder:', 'Browse...', 'Save to:',
        'Trigger', 'Scheduled trigger (date & time)', 'Year', 'Month', 'Day', 'Hour', 'Min', 'Sec',
        'Repeat daily at the same time', 'Countdown trigger', 'Hours', 'Minutes', 'Seconds',
        'Run', 'Start at boot (auto-run and restore task)', 'Start task', 'Stop task', 'Pack now',
        'Ready — configure and click "Start task"', 'Running — next pack in %02d:%02d:%02d (%s)', 'Log',
        'Please select a valid source folder', 'Please select a ZIP destination folder',
        'Month must be between 1 and 12', '%d/%02d has only %d days; set Day to 1-%d',
        'Hour/minute/second out of range', 'The set time is in the past; choose a future time',
        'Countdown must be greater than 0 seconds',
        'A task is running. Closing will stop it (minimise to keep it running).\nExit anyway?',
        'Failed to create window', 'Pack failed: source or destination folder not set',
        'Packing: ', 'Packed: %s', '%d files, original %.2f MB -> archive %.2f MB',
        'Pack failed: ', 'Pack failed: unknown error', 'Task started, trigger time: %s',
        'Restored the previous scheduled task', 'Restored the task using the saved countdown',
        'Task stopped manually', 'Task stopped', 'Trigger time reached, packing ...',
        'Daily repeat: next trigger %s', 'Task finished (one-time task stopped)',
        '%d/%02d has only %d days; Day adjusted to %d', 'Registry write failed: %s',
        'Auto-start enabled', 'Auto-start disabled', 'Launched by auto-start',
        'No valid task to restore', 'Skipped unreadable file: ', 'Source folder does not exist: ',
        'Destination folder not specified', 'Failed to create ZIP: ', 'Failed to write ZIP: ',
        'Failed to open the Run registry key', 'Failed to write registry', 'Failed to delete registry value',
    ]),
    # ---------------- 5. 欧洲西班牙语 ----------------
    ('es-ES', '0C0A', 'Español (España) (es-ES)', 0, 'Segoe UI', [
        'AutoPacker', 'Idioma', 'Seguir el sistema',
        'Empaquetado', 'Carpeta de origen:', 'Examinar...', 'Guardar en:',
        'Disparador', 'Disparo programado (fecha y hora)', 'Año', 'Mes', 'Día', 'Hora', 'Min', 'Seg',
        'Repetir cada día a la misma hora', 'Disparo por cuenta atrás', 'Horas', 'Minutos', 'Segundos',
        'Ejecución', 'Iniciar al arrancar (ejecutar y restaurar tarea automáticamente)',
        'Iniciar tarea', 'Detener tarea', 'Empaquetar ahora',
        'Listo — configure y pulse "Iniciar tarea"', 'En ejecución — próximo empaquetado en %02d:%02d:%02d (%s)', 'Registro',
        'Seleccione una carpeta de origen válida', 'Seleccione la carpeta de destino del ZIP',
        'El mes debe estar entre 1 y 12', '%d/%02d solo tiene %d días; ajuste Día a 1-%d',
        'Hora/minuto/segundo fuera de rango', 'La hora establecida ya pasó; elija una hora futura',
        'La cuenta atrás debe ser mayor que 0 segundos',
        'Hay una tarea en ejecución. Al cerrar se detendrá (minimice para mantenerla activa).\n¿Salir de todos modos?',
        'No se pudo crear la ventana', 'Error al empaquetar: carpeta de origen o destino no establecida',
        'Empaquetando: ', 'Empaquetado completado: %s', '%d archivos, original %.2f MB -> comprimido %.2f MB',
        'Error al empaquetar: ', 'Error al empaquetar: error desconocido',
        'Tarea iniciada, hora de disparo: %s', 'Tarea programada anterior restaurada automáticamente',
        'Tarea restaurada con la cuenta atrás guardada', 'Tarea detenida manualmente', 'Tarea detenida',
        'Hora de disparo alcanzada, empaquetando ...', 'Repetición diaria: próximo disparo %s',
        'Tarea finalizada (tarea única detenida)', '%d/%02d solo tiene %d días; Día ajustado a %d',
        'Error al escribir en el registro: %s', 'Inicio automático activado', 'Inicio automático desactivado',
        'Iniciado por el arranque automático', 'No se encontró ninguna tarea válida para restaurar',
        'Se omitió el archivo ilegible: ', 'La carpeta de origen no existe: ',
        'Carpeta de destino no especificada', 'No se pudo crear el ZIP: ', 'No se pudo escribir el ZIP: ',
        'No se pudo abrir la clave Run del registro', 'Error al escribir en el registro',
        'Error al eliminar el valor del registro',
    ]),
    # ---------------- 6. 拉美西班牙语 ----------------
    ('es-419', '0C0A', 'Español (Latinoamérica) (es-419)', 0, 'Segoe UI', [
        'AutoPacker', 'Idioma', 'Seguir el sistema',
        'Empaquetado', 'Carpeta de origen:', 'Explorar...', 'Guardar en:',
        'Disparador', 'Disparo programado (fecha y hora)', 'Año', 'Mes', 'Día', 'Hora', 'Min', 'Seg',
        'Repetir todos los días a la misma hora', 'Disparo por cuenta regresiva', 'Horas', 'Minutos', 'Segundos',
        'Ejecución', 'Iniciar al arrancar (ejecutar y restaurar tarea automáticamente)',
        'Iniciar tarea', 'Detener tarea', 'Empaquetar ahora',
        'Listo — configure y haga clic en "Iniciar tarea"', 'En ejecución — próximo empaquetado en %02d:%02d:%02d (%s)', 'Registro',
        'Seleccione una carpeta de origen válida', 'Seleccione la carpeta de destino del ZIP',
        'El mes debe estar entre 1 y 12', '%d/%02d solo tiene %d días; ajuste Día a 1-%d',
        'Hora/minuto/segundo fuera de rango', 'La hora configurada ya pasó; elija una hora futura',
        'La cuenta regresiva debe ser mayor que 0 segundos',
        'Hay una tarea en ejecución. Al cerrar se detendrá (minimice para mantenerla activa).\n¿Salir de todos modos?',
        'No se pudo crear la ventana', 'Error al empaquetar: carpeta de origen o destino no configurada',
        'Empaquetando: ', 'Empaquetado completado: %s', '%d archivos, original %.2f MB -> comprimido %.2f MB',
        'Error al empaquetar: ', 'Error al empaquetar: error desconocido',
        'Tarea iniciada, hora de disparo: %s', 'Tarea programada anterior restaurada automáticamente',
        'Tarea restaurada con la cuenta regresiva guardada', 'Tarea detenida manualmente', 'Tarea detenida',
        'Hora de disparo alcanzada, empaquetando ...', 'Repetición diaria: próximo disparo %s',
        'Tarea finalizada (tarea única detenida)', '%d/%02d solo tiene %d días; Día ajustado a %d',
        'Error al escribir en el registro: %s', 'Inicio automático activado', 'Inicio automático desactivado',
        'Iniciado por el arranque automático', 'No se encontró ninguna tarea válida para restaurar',
        'Se omitió el archivo ilegible: ', 'La carpeta de origen no existe: ',
        'Carpeta de destino no especificada', 'No se pudo crear el ZIP: ', 'No se pudo escribir el ZIP: ',
        'No se pudo abrir la clave Run del registro', 'Error al escribir en el registro',
        'Error al eliminar el valor del registro',
    ]),
    # ---------------- 7. 欧洲葡萄牙语 ----------------
    ('pt-PT', '0816', 'Português (Portugal) (pt-PT)', 0, 'Segoe UI', [
        'AutoPacker', 'Idioma', 'Seguir o sistema',
        'Empacotamento', 'Pasta de origem:', 'Procurar...', 'Guardar em:',
        'Gatilho', 'Gatilho agendado (data e hora)', 'Ano', 'Mês', 'Dia', 'Hora', 'Min', 'Seg',
        'Repetir diariamente à mesma hora', 'Gatilho por contagem decrescente', 'Horas', 'Minutos', 'Segundos',
        'Execução', 'Iniciar no arranque (executar e restaurar tarefa automaticamente)',
        'Iniciar tarefa', 'Parar tarefa', 'Empacotar agora',
        'Pronto — configure e clique em "Iniciar tarefa"', 'Em execução — próximo empacotamento em %02d:%02d:%02d (%s)', 'Registo',
        'Selecione uma pasta de origem válida', 'Selecione a pasta de destino do ZIP',
        'O mês deve estar entre 1 e 12', '%d/%02d tem apenas %d dias; ajuste Dia para 1-%d',
        'Hora/minuto/segundo fora do intervalo', 'A hora definida já passou; escolha uma hora futura',
        'A contagem decrescente deve ser superior a 0 segundos',
        'Há uma tarefa em execução. Fechar irá interrompê-la (minimize para a manter em execução).\nSair assim mesmo?',
        'Falha ao criar a janela', 'Falha no empacotamento: pasta de origem ou destino não definida',
        'A empacotar: ', 'Empacotamento concluído: %s', '%d ficheiros, original %.2f MB -> comprimido %.2f MB',
        'Falha no empacotamento: ', 'Falha no empacotamento: erro desconhecido',
        'Tarefa iniciada, hora de gatilho: %s', 'Tarefa agendada anterior restaurada automaticamente',
        'Tarefa restaurada com a contagem decrescente guardada', 'Tarefa parada manualmente', 'Tarefa parada',
        'Hora de gatilho alcançada, a empacotar ...', 'Repetição diária: próximo gatilho %s',
        'Tarefa concluída (tarefa única parada)', '%d/%02d tem apenas %d dias; Dia ajustado para %d',
        'Falha ao escrever no registo: %s', 'Início automático ativado', 'Início automático desativado',
        'Iniciado pelo arranque automático', 'Não foi encontrada nenhuma tarefa válida para restaurar',
        'Ficheiro ilegível ignorado: ', 'A pasta de origem não existe: ',
        'Pasta de destino não especificada', 'Falha ao criar o ZIP: ', 'Falha ao escrever o ZIP: ',
        'Falha ao abrir a chave Run do registo', 'Falha ao escrever no registo',
        'Falha ao eliminar o valor do registo',
    ]),
    # ---------------- 8. 巴西葡萄牙语 ----------------
    ('pt-BR', '0416', 'Português (Brasil) (pt-BR)', 0, 'Segoe UI', [
        'AutoPacker', 'Idioma', 'Seguir o sistema',
        'Empacotamento', 'Pasta de origem:', 'Procurar...', 'Salvar em:',
        'Gatilho', 'Gatilho agendado (data e hora)', 'Ano', 'Mês', 'Dia', 'Hora', 'Min', 'Seg',
        'Repetir diariamente no mesmo horário', 'Gatilho por contagem regressiva', 'Horas', 'Minutos', 'Segundos',
        'Execução', 'Iniciar na inicialização (executar e restaurar tarefa automaticamente)',
        'Iniciar tarefa', 'Parar tarefa', 'Empacotar agora',
        'Pronto — configure e clique em "Iniciar tarefa"', 'Em execução — próximo empacotamento em %02d:%02d:%02d (%s)', 'Registro',
        'Selecione uma pasta de origem válida', 'Selecione a pasta de destino do ZIP',
        'O mês deve estar entre 1 e 12', '%d/%02d tem apenas %d dias; ajuste Dia para 1-%d',
        'Hora/minuto/segundo fora do intervalo', 'O horário definido já passou; escolha um horário futuro',
        'A contagem regressiva deve ser maior que 0 segundos',
        'Há uma tarefa em execução. Fechar irá interrompê-la (minimize para mantê-la em execução).\nSair mesmo assim?',
        'Falha ao criar a janela', 'Falha no empacotamento: pasta de origem ou destino não configurada',
        'Empacotando: ', 'Empacotamento concluído: %s', '%d arquivos, original %.2f MB -> compactado %.2f MB',
        'Falha no empacotamento: ', 'Falha no empacotamento: erro desconhecido',
        'Tarefa iniciada, horário de gatilho: %s', 'Tarefa agendada anterior restaurada automaticamente',
        'Tarefa restaurada com a contagem regressiva salva', 'Tarefa parada manualmente', 'Tarefa parada',
        'Horário de gatilho alcançado, empacotando ...', 'Repetição diária: próximo gatilho %s',
        'Tarefa concluída (tarefa única parada)', '%d/%02d tem apenas %d dias; Dia ajustado para %d',
        'Falha ao escrever no registro: %s', 'Início automático ativado', 'Início automático desativado',
        'Iniciado pela inicialização automática', 'Nenhuma tarefa válida encontrada para restaurar',
        'Arquivo ilegível ignorado: ', 'A pasta de origem não existe: ',
        'Pasta de destino não especificada', 'Falha ao criar o ZIP: ', 'Falha ao escrever o ZIP: ',
        'Falha ao abrir a chave Run do registro', 'Falha ao escrever no registro',
        'Falha ao excluir o valor do registro',
    ]),
    # ---------------- 9. 欧洲法语 ----------------
    ('fr-FR', '040C', 'Français (France) (fr-FR)', 0, 'Segoe UI', [
        'AutoPacker', 'Langue', 'Suivre le système',
        'Emballage', 'Dossier source :', 'Parcourir...', 'Enregistrer dans :',
        'Déclencheur', 'Déclenchement planifié (date et heure)', 'Année', 'Mois', 'Jour', 'Heure', 'Min', 'Sec',
        'Répéter chaque jour à la même heure', 'Déclenchement par compte à rebours', 'Heures', 'Minutes', 'Secondes',
        'Exécution', 'Démarrer au boot (exécuter et restaurer la tâche automatiquement)',
        'Démarrer la tâche', 'Arrêter la tâche', 'Emballer maintenant',
        'Prêt — configurez puis cliquez sur "Démarrer la tâche"', 'En cours — prochain emballage dans %02d:%02d:%02d (%s)', 'Journal',
        'Veuillez sélectionner un dossier source valide', 'Veuillez sélectionner le dossier de destination du ZIP',
        'Le mois doit être compris entre 1 et 12', '%d/%02d ne compte que %d jours ; réglez Jour sur 1-%d',
        'Heure/minute/seconde hors limites', "L'heure définie est dépassée ; choisissez une heure future",
        'Le compte à rebours doit être supérieur à 0 seconde',
        "Une tâche est en cours. La fermeture l'arrêtera (minimisez pour la laisser tourner).\nQuitter quand même ?",
        "Échec de la création de la fenêtre", "Échec de l'emballage : dossier source ou destination non défini",
        'Emballage en cours : ', 'Emballage terminé : %s', '%d fichiers, original %.2f Mo -> archive %.2f Mo',
        "Échec de l'emballage : ", "Échec de l'emballage : erreur inconnue",
        'Tâche démarrée, déclenchement le %s', 'Tâche planifiée précédente restaurée automatiquement',
        'Tâche restaurée avec le compte à rebours enregistré', 'Tâche arrêtée manuellement', 'Tâche arrêtée',
        'Heure de déclenchement atteinte, emballage ...', 'Répétition quotidienne : prochain déclenchement %s',
        'Tâche terminée (tâche unique arrêtée)', '%d/%02d ne compte que %d jours ; Jour ajusté à %d',
        "Échec de l'écriture dans le registre : %s", 'Démarrage automatique activé', 'Démarrage automatique désactivé',
        'Lancé par le démarrage automatique', 'Aucune tâche valide à restaurer',
        'Fichier illisible ignoré : ', "Le dossier source n'existe pas : ",
        'Dossier de destination non spécifié', 'Impossible de créer le ZIP : ', "Impossible d'écrire le ZIP : ",
        "Impossible d'ouvrir la clé Run du registre", "Échec de l'écriture dans le registre",
        'Échec de la suppression de la valeur du registre',
    ]),
    # ---------------- 10. 魁北克法语 ----------------
    ('fr-CA', '0C0C', 'Français (Canada) (fr-CA)', 0, 'Segoe UI', [
        'AutoPacker', 'Langue', 'Suivre le système',
        'Emballage', 'Dossier source :', 'Parcourir...', 'Enregistrer dans :',
        'Déclencheur', 'Déclenchement planifié (date et heure)', 'Année', 'Mois', 'Jour', 'Heure', 'Min', 'Sec',
        'Répéter à tous les jours à la même heure', 'Déclenchement par compte à rebours', 'Heures', 'Minutes', 'Secondes',
        'Exécution', 'Démarrer au démarrage (exécuter et restaurer la tâche automatiquement)',
        'Démarrer la tâche', 'Arrêter la tâche', 'Emballer maintenant',
        'Prêt — configurez puis cliquez sur "Démarrer la tâche"', 'En cours — prochain emballage dans %02d:%02d:%02d (%s)', 'Journal',
        'Veuillez sélectionner un dossier source valide', 'Veuillez sélectionner le dossier de destination du ZIP',
        'Le mois doit être compris entre 1 et 12', '%d/%02d ne compte que %d jours ; réglez Jour sur 1-%d',
        'Heure/minute/seconde hors limites', "L'heure définie est dépassée ; choisissez une heure future",
        'Le compte à rebours doit être supérieur à 0 seconde',
        "Une tâche est en cours. La fermeture l'arrêtera (minimisez pour la laisser tourner).\nQuitter quand même ?",
        "Échec de la création de la fenêtre", "Échec de l'emballage : dossier source ou destination non défini",
        'Emballage en cours : ', 'Emballage terminé : %s', '%d fichiers, original %.2f Mo -> archive %.2f Mo',
        "Échec de l'emballage : ", "Échec de l'emballage : erreur inconnue",
        'Tâche démarrée, déclenchement le %s', 'Tâche planifiée précédente restaurée automatiquement',
        'Tâche restaurée avec le compte à rebours enregistré', 'Tâche arrêtée manuellement', 'Tâche arrêtée',
        'Heure de déclenchement atteinte, emballage ...', 'Répétition quotidienne : prochain déclenchement %s',
        'Tâche terminée (tâche unique arrêtée)', '%d/%02d ne compte que %d jours ; Jour ajusté à %d',
        "Échec de l'écriture dans le registre : %s", 'Démarrage automatique activé', 'Démarrage automatique désactivé',
        'Lancé par le démarrage automatique', 'Aucune tâche valide à restaurer',
        'Fichier illisible ignoré : ', "Le dossier source n'existe pas : ",
        'Dossier de destination non spécifié', 'Impossible de créer le ZIP : ', "Impossible d'écrire le ZIP : ",
        "Impossible d'ouvrir la clé Run du registre", "Échec de l'écriture dans le registre",
        'Échec de la suppression de la valeur du registre',
    ]),
    # ---------------- 11. 标准德语 ----------------
    ('de-DE', '0407', 'Deutsch (Deutschland) (de-DE)', 0, 'Segoe UI', [
        'AutoPacker', 'Sprache', 'System folgen',
        'Paketierung', 'Quellordner:', 'Durchsuchen...', 'Speichern unter:',
        'Auslöser', 'Zeitgesteuerter Auslöser (Datum & Uhrzeit)', 'Jahr', 'Monat', 'Tag', 'Stunde', 'Min', 'Sek',
        'Täglich zur gleichen Uhrzeit wiederholen', 'Countdown-Auslöser', 'Stunden', 'Minuten', 'Sekunden',
        'Ausführung', 'Beim Start ausführen (Aufgabe automatisch starten und wiederherstellen)',
        'Aufgabe starten', 'Aufgabe stoppen', 'Jetzt packen',
        'Bereit — Einstellungen vornehmen und auf "Aufgabe starten" klicken', 'Läuft — nächste Paketierung in %02d:%02d:%02d (%s)', 'Protokoll',
        'Bitte einen gültigen Quellordner auswählen', 'Bitte den ZIP-Zielordner auswählen',
        'Der Monat muss zwischen 1 und 12 liegen', '%d/%02d hat nur %d Tage; Tag auf 1-%d setzen',
        'Stunde/Minute/Sekunde außerhalb des gültigen Bereichs',
        'Die eingestellte Zeit liegt in der Vergangenheit; bitte eine zukünftige Zeit wählen',
        'Der Countdown muss größer als 0 Sekunden sein',
        'Eine Aufgabe läuft. Beim Schließen wird sie beendet (minimieren, damit sie weiterläuft).\nTrotzdem beenden?',
        'Fenster konnte nicht erstellt werden', 'Paketierung fehlgeschlagen: Quell- oder Zielordner nicht festgelegt',
        'Paketierung läuft: ', 'Paketierung abgeschlossen: %s', '%d Dateien, original %.2f MB -> Archiv %.2f MB',
        'Paketierung fehlgeschlagen: ', 'Paketierung fehlgeschlagen: unbekannter Fehler',
        'Aufgabe gestartet, Auslöserzeit: %s', 'Vorherige zeitgesteuerte Aufgabe automatisch wiederhergestellt',
        'Aufgabe mit gespeichertem Countdown wiederhergestellt', 'Aufgabe manuell gestoppt', 'Aufgabe gestoppt',
        'Auslöserzeit erreicht, Paketierung läuft ...', 'Tägliche Wiederholung: nächster Auslöser %s',
        'Aufgabe abgeschlossen (einmalige Aufgabe gestoppt)', '%d/%02d hat nur %d Tage; Tag auf %d korrigiert',
        'Registrierung fehlgeschlagen: %s', 'Autostart aktiviert', 'Autostart deaktiviert',
        'Durch Autostart gestartet', 'Keine gültige Aufgabe zum Wiederherstellen gefunden',
        'Unlesbare Datei übersprungen: ', 'Quellordner existiert nicht: ',
        'Zielordner nicht angegeben', 'ZIP konnte nicht erstellt werden: ', 'ZIP konnte nicht geschrieben werden: ',
        'Run-Registrierungsschlüssel konnte nicht geöffnet werden', 'Registrierung fehlgeschlagen',
        'Registrierungswert konnte nicht gelöscht werden',
    ]),
    # ---------------- 12. 瑞士高地德语（无 ß） ----------------
    ('de-CH', '0807', 'Deutsch (Schweiz) (de-CH)', 0, 'Segoe UI', [
        'AutoPacker', 'Sprache', 'System folgen',
        'Paketierung', 'Quellordner:', 'Durchsuchen...', 'Speichern unter:',
        'Auslöser', 'Zeitgesteuerter Auslöser (Datum & Uhrzeit)', 'Jahr', 'Monat', 'Tag', 'Stunde', 'Min', 'Sek',
        'Täglich zur gleichen Uhrzeit wiederholen', 'Countdown-Auslöser', 'Stunden', 'Minuten', 'Sekunden',
        'Ausführung', 'Beim Start ausführen (Aufgabe automatisch starten und wiederherstellen)',
        'Aufgabe starten', 'Aufgabe stoppen', 'Sofort packen',
        'Bereit — Einstellungen vornehmen und auf "Aufgabe starten" klicken', 'Läuft — nächste Paketierung in %02d:%02d:%02d (%s)', 'Protokoll',
        'Bitte einen gültigen Quellordner auswählen', 'Bitte den ZIP-Zielordner auswählen',
        'Der Monat muss zwischen 1 und 12 liegen', '%d/%02d hat nur %d Tage; Tag auf 1-%d setzen',
        'Stunde/Minute/Sekunde ausserhalb des gültigen Bereichs',
        'Die eingestellte Zeit liegt in der Vergangenheit; bitte eine zukünftige Zeit wählen',
        'Der Countdown muss grösser als 0 Sekunden sein',
        'Eine Aufgabe läuft. Beim Schliessen wird sie beendet (minimieren, damit sie weiterläuft).\nTrotzdem beenden?',
        'Fenster konnte nicht erstellt werden', 'Paketierung fehlgeschlagen: Quell- oder Zielordner nicht festgelegt',
        'Paketierung läuft: ', 'Paketierung abgeschlossen: %s', '%d Dateien, original %.2f MB -> Archiv %.2f MB',
        'Paketierung fehlgeschlagen: ', 'Paketierung fehlgeschlagen: unbekannter Fehler',
        'Aufgabe gestartet, Auslöserzeit: %s', 'Vorherige zeitgesteuerte Aufgabe automatisch wiederhergestellt',
        'Aufgabe mit gespeichertem Countdown wiederhergestellt', 'Aufgabe manuell gestoppt', 'Aufgabe gestoppt',
        'Auslöserzeit erreicht, Paketierung läuft ...', 'Tägliche Wiederholung: nächster Auslöser %s',
        'Aufgabe abgeschlossen (einmalige Aufgabe gestoppt)', '%d/%02d hat nur %d Tage; Tag auf %d korrigiert',
        'Registrierung fehlgeschlagen: %s', 'Autostart aktiviert', 'Autostart deaktiviert',
        'Durch Autostart gestartet', 'Keine gültige Aufgabe zum Wiederherstellen gefunden',
        'Unlesbare Datei übersprungen: ', 'Quellordner existiert nicht: ',
        'Zielordner nicht angegeben', 'ZIP konnte nicht erstellt werden: ', 'ZIP konnte nicht geschrieben werden: ',
        'Run-Registrierungsschlüssel konnte nicht geöffnet werden', 'Registrierung fehlgeschlagen',
        'Registrierungswert konnte nicht gelöscht werden',
    ]),
    # ---------------- 13. 日语 ----------------
    ('ja-JP', '0411', '日本語 (ja-JP)', 0, 'Yu Gothic UI', [
        'AutoPacker', '言語', 'システムに従う',
        'パッケージ設定', '元のフォルダー:', '参照...', '保存先:',
        'トリガー', '日時を指定して実行', '年', '月', '日', '時', '分', '秒',
        '毎日同じ時刻に繰り返す', 'カウントダウンで実行', '時間', '分', '秒',
        '実行', '起動時に自動実行（システム起動後に自動実行してタスクを復元）',
        'タスクを開始', 'タスクを停止', '今すぐパッケージ',
        '準備完了 — 設定して「タスクを開始」をクリックしてください', '実行中 — 次のパッケージまで %02d:%02d:%02d （%s）', 'ログ',
        '有効な元のフォルダーを選択してください', 'ZIP の保存先フォルダーを選択してください',
        '月は 1～12 の範囲で指定してください', '%d年%d月は %d 日までです。「日」を 1～%d に調整してください',
        '時/分/秒が有効な範囲を超えています', '指定時刻は既に過ぎています。将来の時刻を選択してください',
        'カウントダウンは 0 秒より大きくしてください',
        'タスクが実行中です。閉じるとタスクが停止します（最小化すると実行を継続できます）。\n終了しますか？',
        'ウィンドウの作成に失敗しました', 'パッケージ失敗: 元または保存先フォルダーが未設定です',
        'パッケージ開始: ', 'パッケージ完了: %s', '%d 個のファイル、元 %.2f MB -> 圧縮 %.2f MB',
        'パッケージ失敗: ', 'パッケージ失敗: 不明なエラー',
        'タスクを開始しました。実行時刻: %s', '前回の定時タスクを自動的に復元しました',
        '保存されたカウントダウン設定でタスクを復元しました', 'タスクを手動で停止しました', 'タスクを停止しました',
        '実行時刻になりました。パッケージを実行します ...', '毎日繰り返し: 次回の実行 %s',
        'タスクが完了しました（1 回限りのタスクを停止しました）',
        '%d年%d月は %d 日までです。日付を %d 日に自動調整しました',
        'レジストリへの書き込みに失敗: %s', '自動起動を有効にしました', '自動起動を無効にしました',
        '自動起動によって起動されました', '復元できる有効なタスクが見つかりません',
        '読み取れないファイルをスキップ: ', '元のフォルダーが存在しません: ',
        '保存先フォルダーが指定されていません', 'ZIP を作成できません: ', 'ZIP に書き込めません: ',
        'レジストリの Run キーを開けません', 'レジストリへの書き込みに失敗しました',
        'レジストリ値の削除に失敗しました',
    ]),
    # ---------------- 14. 俄语 ----------------
    ('ru-RU', '0419', 'Русский (ru-RU)', 0, 'Segoe UI', [
        'AutoPacker', 'Язык', 'Как в системе',
        'Упаковка', 'Исходная папка:', 'Обзор...', 'Сохранить в:',
        'Триггер', 'Запуск по расписанию (дата и время)', 'Год', 'Месяц', 'День', 'Час', 'Мин', 'Сек',
        'Повторять каждый день в одно время', 'Запуск по таймеру', 'Часы', 'Минуты', 'Секунды',
        'Запуск', 'Запуск при входе в систему (автозапуск и восстановление задачи)',
        'Запустить задачу', 'Остановить задачу', 'Упаковать сейчас',
        'Готово — настройте и нажмите «Запустить задачу»', 'Выполняется — следующая упаковка через %02d:%02d:%02d (%s)', 'Журнал',
        'Выберите допустимую исходную папку', 'Выберите папку назначения для ZIP',
        'Месяц должен быть от 1 до 12', '%d/%02d содержит только %d дней; установите День 1-%d',
        'Час/минута/секунда вне допустимого диапазона',
        'Указанное время уже прошло; выберите будущее время', 'Таймер должен быть больше 0 секунд',
        'Задача выполняется. Закрытие остановит её (сверните окно, чтобы продолжить).\nВсё равно выйти?',
        'Не удалось создать окно', 'Ошибка упаковки: не задана исходная папка или папка назначения',
        'Упаковка: ', 'Упаковка завершена: %s', '%d файлов, исходно %.2f МБ -> архив %.2f МБ',
        'Ошибка упаковки: ', 'Ошибка упаковки: неизвестная ошибка',
        'Задача запущена, время срабатывания: %s', 'Предыдущая задача по расписанию восстановлена автоматически',
        'Задача восстановлена с сохранённым таймером', 'Задача остановлена вручную', 'Задача остановлена',
        'Время срабатывания наступило, выполняется упаковка ...',
        'Ежедневный повтор: следующее срабатывание %s', 'Задача завершена (одноразовая задача остановлена)',
        '%d/%02d содержит только %d дней; День изменён на %d', 'Ошибка записи в реестр: %s',
        'Автозапуск включён', 'Автозапуск выключен', 'Запущено при автозапуске',
        'Не найдено допустимой задачи для восстановления', 'Пропущен недоступный для чтения файл: ',
        'Исходная папка не существует: ', 'Папка назначения не указана',
        'Не удалось создать ZIP: ', 'Не удалось записать ZIP: ',
        'Не удалось открыть раздел Run реестра', 'Ошибка записи в реестр', 'Ошибка удаления значения реестра',
    ]),
    # ---------------- 阿拉伯语（RTL） ----------------
    ('ar-SA', '0401', 'العربية (ar-SA)', 1, 'Segoe UI', [
        'AutoPacker', 'اللغة', 'اتباع النظام',
        'إعدادات الحزم', 'المجلد المصدر:', 'تصفح...', 'حفظ في:',
        'طريقة التفعيل', 'تفعيل مجدول (التاريخ والوقت)', 'سنة', 'شهر', 'يوم', 'ساعة', 'د', 'ث',
        'تكرار يومي في نفس الوقت', 'تفعيل بالعد التنازلي', 'ساعات', 'دقائق', 'ثوانٍ',
        'تشغيل', 'بدء التشغيل تلقائياً (تشغيل واستعادة المهمة عند بدء النظام)',
        'بدء المهمة', 'إيقاف المهمة', 'حزم الآن',
        'جاهز — قم بالإعداد ثم انقر "بدء المهمة"', 'قيد التشغيل — الحزم التالي بعد %02d:%02d:%02d (%s)', 'السجل',
        'يرجى اختيار مجلد مصدر صالح', 'يرجى اختيار مجلد حفظ ملف ZIP', 'يجب أن يكون الشهر بين 1 و12',
        'شهر %d/%02d له %d يوماً فقط؛ اضبط اليوم على 1-%d', 'الساعة/الدقيقة/الثانية خارج النطاق',
        'الوقت المحدد مضى؛ اختر وقتاً في المستقبل', 'يجب أن يكون العد التنازلي أكبر من 0 ثانية',
        'توجد مهمة قيد التشغيل. سيؤدي الإغلاق إلى إيقافها (يمكن تصغير النافذة للاستمرار).\nهل تريد الخروج؟',
        'فشل إنشاء النافذة', 'فشل الحزم: المجلد المصدر أو مجلد الحفظ غير محدد',
        'جارٍ الحزم: ', 'اكتمل الحزم: %s', '%d ملفاً، الأصلي %.2f ميجابايت -> المضغوط %.2f ميجابايت',
        'فشل الحزم: ', 'فشل الحزم: خطأ غير معروف', 'تم بدء المهمة، وقت التفعيل: %s',
        'تمت استعادة المهمة المجدولة السابقة تلقائياً', 'تمت استعادة المهمة بالعد التنازلي المحفوظ',
        'تم إيقاف المهمة يدوياً', 'تم إيقاف المهمة', 'حان وقت التفعيل، جارٍ الحزم ...',
        'تكرار يومي: التفعيل التالي %s', 'اكتملت المهمة (تم إيقاف المهمة لمرة واحدة)',
        'شهر %d/%02d له %d يوماً فقط؛ تم ضبط اليوم على %d', 'فشل الكتابة في السجل: %s',
        'تم تفعيل بدء التشغيل التلقائي', 'تم تعطيل بدء التشغيل التلقائي',
        'تم التشغيل بواسطة بدء التشغيل التلقائي', 'لم يتم العثور على مهمة صالحة للاستعادة',
        'تم تخطي ملف غير قابل للقراءة: ', 'المجلد المصدر غير موجود: ', 'مجلد الحفظ غير محدد',
        'تعذر إنشاء ZIP: ', 'تعذر الكتابة في ZIP: ', 'تعذر فتح مفتاح Run في السجل',
        'فشل الكتابة في السجل', 'فشل حذف قيمة السجل',
    ]),
    # ---------------- 15. 印尼语 ----------------
    ('id-ID', '0421', 'Bahasa Indonesia (id-ID)', 0, 'Segoe UI', [
        'AutoPacker', 'Bahasa', 'Ikuti sistem',
        'Pengemasan', 'Folder sumber:', 'Jelajah...', 'Simpan ke:',
        'Pemicu', 'Pemicu terjadwal (tanggal & waktu)', 'Tahun', 'Bulan', 'Hari', 'Jam', 'Menit', 'Detik',
        'Ulangi setiap hari pada jam yang sama', 'Pemicu hitung mundur', 'Jam', 'Menit', 'Detik',
        'Jalankan', 'Mulai saat boot (jalankan dan pulihkan tugas otomatis)',
        'Mulai tugas', 'Hentikan tugas', 'Kemas sekarang',
        'Siap — atur lalu klik "Mulai tugas"', 'Berjalan — pengemasan berikutnya dalam %02d:%02d:%02d (%s)', 'Log',
        'Pilih folder sumber yang valid', 'Pilih folder tujuan ZIP', 'Bulan harus antara 1 dan 12',
        '%d/%02d hanya memiliki %d hari; atur Hari ke 1-%d', 'Jam/menit/detik di luar rentang',
        'Waktu yang ditetapkan sudah lewat; pilih waktu mendatang', 'Hitung mundur harus lebih dari 0 detik',
        'Sebuah tugas sedang berjalan. Menutup akan menghentikannya (minimalkan agar tetap berjalan).\nKeluar tetap saja?',
        'Gagal membuat jendela', 'Pengemasan gagal: folder sumber atau tujuan belum diatur',
        'Mengemas: ', 'Pengemasan selesai: %s', '%d file, asli %.2f MB -> terkompresi %.2f MB',
        'Pengemasan gagal: ', 'Pengemasan gagal: kesalahan tidak diketahui',
        'Tugas dimulai, waktu pemicu: %s', 'Tugas terjadwal sebelumnya dipulihkan otomatis',
        'Tugas dipulihkan dengan hitung mundur tersimpan', 'Tugas dihentikan manual', 'Tugas dihentikan',
        'Waktu pemicu tiba, mengemas ...', 'Ulangi harian: pemicu berikutnya %s',
        'Tugas selesai (tugas sekali jalan dihentikan)', '%d/%02d hanya memiliki %d hari; Hari disesuaikan ke %d',
        'Gagal menulis registri: %s', 'Mulai otomatis diaktifkan', 'Mulai otomatis dinonaktifkan',
        'Diluncurkan oleh mulai otomatis', 'Tidak ada tugas valid untuk dipulihkan',
        'File tidak dapat dibaca dilewati: ', 'Folder sumber tidak ada: ', 'Folder tujuan tidak ditentukan',
        'Gagal membuat ZIP: ', 'Gagal menulis ZIP: ', 'Gagal membuka kunci Run di registri',
        'Gagal menulis registri', 'Gagal menghapus nilai registri',
    ]),
    # ---------------- 17. 马来语 ----------------
    ('ms-MY', '043E', 'Bahasa Melayu (ms-MY)', 0, 'Segoe UI', [
        'AutoPacker', 'Bahasa', 'Ikut sistem',
        'Pembungkusan', 'Folder sumber:', 'Semak imbas...', 'Simpan ke:',
        'Pencetus', 'Pencetus berjadual (tarikh & masa)', 'Tahun', 'Bulan', 'Hari', 'Jam', 'Minit', 'Saat',
        'Ulang setiap hari pada masa yang sama', 'Pencetus kira detik', 'Jam', 'Minit', 'Saat',
        'Jalankan', 'Mula semasa but (jalankan dan pulihkan tugas secara automatik)',
        'Mulakan tugas', 'Hentikan tugas', 'Bungkus sekarang',
        'Sedia — tetapkan kemudian klik "Mulakan tugas"', 'Berjalan — pembungkusan seterusnya dalam %02d:%02d:%02d (%s)', 'Log',
        'Sila pilih folder sumber yang sah', 'Sila pilih folder sasaran ZIP', 'Bulan mestilah antara 1 dan 12',
        '%d/%02d hanya ada %d hari; tetapkan Hari ke 1-%d', 'Jam/minit/saat di luar julat',
        'Masa yang ditetapkan telah lalu; pilih masa akan datang', 'Kira detik mestilah lebih daripada 0 saat',
        'Sebuah tugas sedang berjalan. Menutup akan menghentikannya (minimalkan untuk terus berjalan).\nKeluar tetap?',
        'Gagal mencipta tetingkap', 'Pembungkusan gagal: folder sumber atau sasaran tidak ditetapkan',
        'Membungkus: ', 'Pembungkusan siap: %s', '%d fail, asal %.2f MB -> termampat %.2f MB',
        'Pembungkusan gagal: ', 'Pembungkusan gagal: ralat tidak diketahui',
        'Tugas dimulakan, masa pencetusan: %s', 'Tugas berjadual sebelum ini dipulihkan secara automatik',
        'Tugas dipulihkan dengan kira detik yang disimpan', 'Tugas dihentikan secara manual', 'Tugas dihentikan',
        'Masa pencetusan tiba, membungkus ...', 'Ulang harian: pencetusan seterusnya %s',
        'Tugas siap (tugas sekali gus dihentikan)', '%d/%02d hanya ada %d hari; Hari dilaraskan ke %d',
        'Gagal menulis registry: %s', 'Mula automatik diaktifkan', 'Mula automatik dinyahaktifkan',
        'Dilancarkan oleh mula automatik', 'Tiada tugas sah untuk dipulihkan',
        'Fail tidak boleh dibaca dilangkau: ', 'Folder sumber tidak wujud: ', 'Folder sasaran tidak dinyatakan',
        'Gagal mencipta ZIP: ', 'Gagal menulis ZIP: ', 'Gagal membuka kunci Run registry',
        'Gagal menulis registry', 'Gagal memadam nilai registry',
    ]),
    # ---------------- 18. 韩语 ----------------
    ('ko-KR', '0412', '한국어 (ko-KR)', 0, 'Malgun Gothic', [
        'AutoPacker', '언어', '시스템 설정 따르기',
        '패키징 설정', '원본 폴더:', '찾아보기...', '저장 위치:',
        '트리거', '날짜 및 시간 지정 실행', '년', '월', '일', '시', '분', '초',
        '매일 같은 시간에 반복', '카운트다운 실행', '시간', '분', '초',
        '실행', '시작 시 자동 실행 (시스템 시작 후 자동 실행 및 작업 복원)',
        '작업 시작', '작업 중지', '지금 패키징',
        '준비됨 — 설정한 후 "작업 시작"을 클릭하세요', '실행 중 — 다음 패키징까지 %02d:%02d:%02d (%s)', '로그',
        '유효한 원본 폴더를 선택하세요', 'ZIP 저장 폴더를 선택하세요', '월은 1~12 사이여야 합니다',
        '%d년 %d월은 %d일까지입니다. "일"을 1~%d로 조정하세요', '시/분/초가 유효한 범위를 벗어났습니다',
        '설정한 시간이 이미 지났습니다. 미래 시간을 선택하세요', '카운트다운은 0초보다 커야 합니다',
        '작업이 실행 중입니다. 닫으면 작업이 중지됩니다 (최소화하면 계속 실행).\n그래도 종료하시겠습니까?',
        '창을 만들지 못했습니다', '패키징 실패: 원본 또는 저장 폴더가 설정되지 않았습니다',
        '패키징 시작: ', '패키징 완료: %s', '%d개 파일, 원본 %.2f MB -> 압축 %.2f MB',
        '패키징 실패: ', '패키징 실패: 알 수 없는 오류', '작업이 시작되었습니다. 실행 시간: %s',
        '이전 예약 작업을 자동으로 복원했습니다', '저장된 카운트다운 설정으로 작업을 복원했습니다',
        '작업을 수동으로 중지했습니다', '작업이 중지되었습니다', '실행 시간이 되었습니다. 패키징을 시작합니다 ...',
        '매일 반복: 다음 실행 %s', '작업이 완료되었습니다 (1회성 작업이 중지되었습니다)',
        '%d년 %d월은 %d일까지입니다. 날짜를 %d일로 자동 조정했습니다',
        '레지스트리 쓰기 실패: %s', '자동 시작을 활성화했습니다', '자동 시작을 비활성화했습니다',
        '자동 시작에 의해 실행되었습니다', '복원할 유효한 작업을 찾을 수 없습니다',
        '읽을 수 없는 파일 건너뜀: ', '원본 폴더가 없습니다: ', '저장 폴더가 지정되지 않았습니다',
        'ZIP을 만들 수 없습니다: ', 'ZIP에 쓸 수 없습니다: ', '레지스트리 Run 키를 열 수 없습니다',
        '레지스트리 쓰기에 실패했습니다', '레지스트리 값 삭제에 실패했습니다',
    ]),
    # ---------------- 19. 意大利语 ----------------
    ('it-IT', '0410', 'Italiano (it-IT)', 0, 'Segoe UI', [
        'AutoPacker', 'Lingua', 'Segui il sistema',
        'Pacchettizzazione', 'Cartella di origine:', 'Sfoglia...', 'Salva in:',
        'Attivazione', 'Attivazione pianificata (data e ora)', 'Anno', 'Mese', 'Giorno', 'Ora', 'Min', 'Sec',
        "Ripeti ogni giorno alla stessa ora", 'Attivazione con conto alla rovescia', 'Ore', 'Minuti', 'Secondi',
        'Esecuzione', "Avvia all'avvio (esegui e ripristina l'attività automaticamente)",
        'Avvia attività', 'Ferma attività', 'Pacchettizza ora',
        'Pronto — configura e fai clic su "Avvia attività"', 'In esecuzione — prossima pacchettizzazione tra %02d:%02d:%02d (%s)', 'Registro',
        'Seleziona una cartella di origine valida', 'Seleziona la cartella di destinazione dello ZIP',
        'Il mese deve essere compreso tra 1 e 12', '%d/%02d ha solo %d giorni; imposta Giorno su 1-%d',
        'Ora/minuto/secondo fuori intervallo', "L'ora impostata è passata; scegli un'ora futura",
        'Il conto alla rovescia deve essere maggiore di 0 secondi',
        "Un'attività è in esecuzione. La chiusura la interromperà (minimizza per mantenerla attiva).\nUscire comunque?",
        'Impossibile creare la finestra', 'Pacchettizzazione non riuscita: cartella di origine o destinazione non impostata',
        'Pacchettizzazione in corso: ', 'Pacchettizzazione completata: %s',
        '%d file, originale %.2f MB -> compresso %.2f MB', 'Pacchettizzazione non riuscita: ',
        'Pacchettizzazione non riuscita: errore sconosciuto', 'Attività avviata, ora di attivazione: %s',
        'Attività pianificata precedente ripristinata automaticamente',
        'Attività ripristinata con il conto alla rovescia salvato', 'Attività fermata manualmente', 'Attività fermata',
        'Ora di attivazione raggiunta, pacchettizzazione in corso ...',
        'Ripetizione giornaliera: prossima attivazione %s', 'Attività completata (attività una tantum fermata)',
        '%d/%02d ha solo %d giorni; Giorno impostato su %d', 'Scrittura nel registro non riuscita: %s',
        'Avvio automatico attivato', 'Avvio automatico disattivato', "Avviato dall'avvio automatico",
        'Nessuna attività valida da ripristinare', 'File non leggibile ignorato: ',
        'La cartella di origine non esiste: ', 'Cartella di destinazione non specificata',
        'Impossibile creare lo ZIP: ', 'Impossibile scrivere lo ZIP: ',
        'Impossibile aprire la chiave Run del registro', 'Scrittura nel registro non riuscita',
        'Eliminazione del valore del registro non riuscita',
    ]),
    # ---------------- 20. 荷兰荷兰语 ----------------
    ('nl-NL', '0413', 'Nederlands (Nederland) (nl-NL)', 0, 'Segoe UI', [
        'AutoPacker', 'Taal', 'Systeem volgen',
        'Packen', 'Bronmap:', 'Bladeren...', 'Opslaan in:',
        'Trigger', 'Geplande trigger (datum & tijd)', 'Jaar', 'Maand', 'Dag', 'Uur', 'Min', 'Sec',
        'Dagelijks op hetzelfde tijdstip herhalen', 'Afteltrigger', 'Uren', 'Minuten', 'Seconden',
        'Uitvoeren', 'Starten bij opstarten (taak automatisch uitvoeren en herstellen)',
        'Taak starten', 'Taak stoppen', 'Nu packen',
        'Gereed — configureer en klik op "Taak starten"', 'Actief — volgende pack over %02d:%02d:%02d (%s)', 'Logboek',
        'Selecteer een geldige bronmap', 'Selecteer de doelmap voor het ZIP-bestand',
        'De maand moet tussen 1 en 12 liggen', '%d/%02d heeft slechts %d dagen; stel Dag in op 1-%d',
        'Uur/minuut/seconde buiten bereik', 'De ingestelde tijd is verstreken; kies een toekomstige tijd',
        'De aftelling moet groter zijn dan 0 seconden',
        'Er loopt een taak. Sluiten stopt de taak (minimaliseer om door te laten lopen).\nToch afsluiten?',
        'Kan het venster niet maken', 'Packen mislukt: bron- of doelmap niet ingesteld',
        'Packen bezig: ', 'Packen voltooid: %s', '%d bestanden, origineel %.2f MB -> gecomprimeerd %.2f MB',
        'Packen mislukt: ', 'Packen mislukt: onbekende fout', 'Taak gestart, triggertijd: %s',
        'Vorige geplande taak automatisch hersteld', 'Taak hersteld met opgeslagen aftelling',
        'Taak handmatig gestopt', 'Taak gestopt', 'Triggertijd bereikt, bezig met packen ...',
        'Dagelijkse herhaling: volgende trigger %s', 'Taak voltooid (eenmalige taak gestopt)',
        '%d/%02d heeft slechts %d dagen; Dag aangepast naar %d', 'Schrijven naar register mislukt: %s',
        'Autostart ingeschakeld', 'Autostart uitgeschakeld', 'Gestart door autostart',
        'Geen geldige taak gevonden om te herstellen', 'Onleesbaar bestand overgeslagen: ',
        'Bronmap bestaat niet: ', 'Doelmap niet opgegeven', 'Kan het ZIP-bestand niet maken: ',
        'Kan het ZIP-bestand niet schrijven: ', 'Kan de Run-sleutel in het register niet openen',
        'Schrijven naar register mislukt', 'Verwijderen van registerwaarde mislukt',
    ]),
    # ---------------- 21. 弗拉芒语（比利时荷兰语） ----------------
    ('nl-BE', '0813', 'Vlaams (België) (nl-BE)', 0, 'Segoe UI', [
        'AutoPacker', 'Taal', 'Systeeminstellingen volgen',
        'Verpakken', 'Bronmap:', 'Bladeren...', 'Opslaan in:',
        'Trigger', 'Geplande trigger (datum & tijd)', 'Jaar', 'Maand', 'Dag', 'Uur', 'Min', 'Sec',
        'Elke dag op hetzelfde tijdstip herhalen', 'Afteltrigger', 'Uren', 'Minuten', 'Seconden',
        'Uitvoeren', 'Starten bij opstarten (taak automatisch uitvoeren en herstellen)',
        'Taak starten', 'Taak stoppen', 'Nu zippen',
        'Gereed — configureer en klik op "Taak starten"', 'Actief — volgende verpakking over %02d:%02d:%02d (%s)', 'Logboek',
        'Selecteer een geldige bronmap', 'Selecteer de doelmap voor het ZIP-bestand',
        'De maand moet tussen 1 en 12 liggen', '%d/%02d heeft slechts %d dagen; stel Dag in op 1-%d',
        'Uur/minuut/seconde buiten bereik', 'De ingestelde tijd is verstreken; kies een toekomstige tijd',
        'De aftelling moet groter zijn dan 0 seconden',
        'Er loopt een taak. Sluiten stopt de taak (minimaliseer om door te laten lopen).\nToch stoppen?',
        'Kan het venster niet maken', 'Verpakken mislukt: bron- of doelmap niet ingesteld',
        'Verpakken bezig: ', 'Verpakken voltooid: %s', '%d bestanden, origineel %.2f MB -> gecomprimeerd %.2f MB',
        'Verpakken mislukt: ', 'Verpakken mislukt: onbekende fout', 'Taak gestart, triggertijd: %s',
        'Vorige geplande taak automatisch hersteld', 'Taak hersteld met opgeslagen aftelling',
        'Taak handmatig gestopt', 'Taak gestopt', 'Triggertijd bereikt, bezig met verpakken ...',
        'Dagelijkse herhaling: volgende trigger %s', 'Taak voltooid (eenmalige taak gestopt)',
        '%d/%02d heeft slechts %d dagen; Dag aangepast naar %d', 'Schrijven naar register mislukt: %s',
        'Autostart ingeschakeld', 'Autostart uitgeschakeld', 'Gestart door autostart',
        'Geen geldige taak gevonden om te herstellen', 'Onleesbaar bestand overgeslagen: ',
        'Bronmap bestaat niet: ', 'Doelmap niet opgegeven', 'Kan het ZIP-bestand niet maken: ',
        'Kan het ZIP-bestand niet schrijven: ', 'Kan de Run-sleutel in het register niet openen',
        'Schrijven naar register mislukt', 'Verwijderen van registerwaarde mislukt',
    ]),
    # ---------------- 22. 越南语 ----------------
    ('vi-VN', '042A', 'Tiếng Việt (vi-VN)', 0, 'Segoe UI', [
        'AutoPacker', 'Ngôn ngữ', 'Theo hệ thống',
        'Đóng gói', 'Thư mục nguồn:', 'Duyệt...', 'Lưu vào:',
        'Kích hoạt', 'Kích hoạt theo lịch (ngày & giờ)', 'Năm', 'Tháng', 'Ngày', 'Giờ', 'Phút', 'Giây',
        'Lặp lại mỗi ngày vào cùng một giờ', 'Kích hoạt đếm ngược', 'Giờ', 'Phút', 'Giây',
        'Chạy', 'Tự chạy khi khởi động (tự chạy và khôi phục tác vụ)',
        'Bắt đầu tác vụ', 'Dừng tác vụ', 'Đóng gói ngay',
        'Sẵn sàng — thiết lập rồi nhấn "Bắt đầu tác vụ"', 'Đang chạy — lần đóng gói tiếp theo sau %02d:%02d:%02d (%s)', 'Nhật ký',
        'Vui chọn thư mục nguồn hợp lệ', 'Vui chọn thư mục lưu ZIP', 'Tháng phải nằm trong khoảng 1 đến 12',
        '%d/%02d chỉ có %d ngày; hãy đặt Ngày thành 1-%d', 'Giờ/phút/giây ngoài phạm vi',
        'Thời gian đã đặt đã qua; hãy chọn thời gian trong tương lai', 'Đếm ngược phải lớn hơn 0 giây',
        'Một tác vụ đang chạy. Đóng sẽ dừng tác vụ (thu nhỏ để tiếp tục chạy).\nVẫn thoát?',
        'Không tạo được cửa sổ', 'Đóng gói thất bại: chưa đặt thư mục nguồn hoặc đích',
        'Đang đóng gói: ', 'Đóng gói hoàn tất: %s', '%d tệp, gốc %.2f MB -> nén %.2f MB',
        'Đóng gói thất bại: ', 'Đóng gói thất bại: lỗi không xác định',
        'Tác vụ đã bắt đầu, thời gian kích hoạt: %s', 'Đã tự khôi phục tác vụ theo lịch trước đó',
        'Đã khôi phục tác vụ với đếm ngược đã lưu', 'Đã dừng tác vụ thủ công', 'Đã dừng tác vụ',
        'Đến thời gian kích hoạt, đang đóng gói ...', 'Lặp hằng ngày: kích hoạt tiếp theo %s',
        'Tác vụ hoàn tất (tác vụ một lần đã dừng)', '%d/%02d chỉ có %d ngày; Ngày đã được chỉnh thành %d',
        'Ghi registry thất bại: %s', 'Đã bật tự chạy', 'Đã tắt tự chạy', 'Được khởi chạy bởi tự chạy',
        'Không tìm thấy tác vụ hợp lệ để khôi phục', 'Bỏ qua tệp không đọc được: ',
        'Thư mục nguồn không tồn tại: ', 'Chưa chỉ định thư mục đích', 'Không tạo được ZIP: ',
        'Không ghi được ZIP: ', 'Không mở được khóa Run trong registry', 'Ghi registry thất bại',
        'Xóa giá trị registry thất bại',
    ]),
    # ---------------- 23. 波兰语 ----------------
    ('pl-PL', '0415', 'Polski (pl-PL)', 0, 'Segoe UI', [
        'AutoPacker', 'Język', 'Zgodnie z systemem',
        'Pakowanie', 'Folder źródłowy:', 'Przeglądaj...', 'Zapisz w:',
        'Wyzwalacz', 'Wyzwalacz według harmonogramu (data i godzina)', 'Rok', 'Miesiąc', 'Dzień', 'Godzina', 'Min', 'Sek',
        'Powtarzaj codziennie o tej samej godzinie', 'Wyzwalacz odliczania', 'Godziny', 'Minuty', 'Sekundy',
        'Uruchamianie', 'Uruchom przy starcie (automatycznie uruchom i przywróć zadanie)',
        'Uruchom zadanie', 'Zatrzymaj zadanie', 'Pakuj teraz',
        'Gotowe — skonfiguruj i kliknij "Uruchom zadanie"', 'Działa — następne pakowanie za %02d:%02d:%02d (%s)', 'Dziennik',
        'Wybierz prawidłowy folder źródłowy', 'Wybierz folder docelowy ZIP',
        'Miesiąc musi być z przedziału 1–12', '%d/%02d ma tylko %d dni; ustaw Dzień na 1-%d',
        'Godzina/minuta/sekunda poza zakresem', 'Ustawiony czas już minął; wybierz przyszły czas',
        'Odliczanie musi być większe niż 0 sekund',
        'Zadanie jest uruchomione. Zamknięcie je zatrzyma (zminimalizuj, aby kontynuować).\nMimo wszystko wyjść?',
        'Nie udało się utworzyć okna', 'Pakowanie nie powiodło się: nie ustawiono folderu źródłowego lub docelowego',
        'Pakowanie: ', 'Pakowanie zakończone: %s', '%d plików, oryginał %.2f MB -> archiwum %.2f MB',
        'Pakowanie nie powiodło się: ', 'Pakowanie nie powiodło się: nieznany błąd',
        'Zadanie uruchomione, czas wyzwalania: %s', 'Poprzednie zaplanowane zadanie przywrócone automatycznie',
        'Zadanie przywrócone z zapisanym odliczaniem', 'Zadanie zatrzymane ręcznie', 'Zadanie zatrzymane',
        'Nadszedł czas wyzwalania, pakowanie ...', 'Codzienne powtarzanie: następne wyzwalanie %s',
        'Zadanie zakończone (zadanie jednorazowe zatrzymane)', '%d/%02d ma tylko %d dni; Dzień dostosowany do %d',
        'Zapis do rejestru nie powiódł się: %s', 'Autostart włączony', 'Autostart wyłączony',
        'Uruchomione przez autostart', 'Nie znaleziono prawidłowego zadania do przywrócenia',
        'Pominięto nieczytelny plik: ', 'Folder źródłowy nie istnieje: ', 'Nie określono folderu docelowego',
        'Nie udało się utworzyć ZIP: ', 'Nie udało się zapisać ZIP: ',
        'Nie udało się otworzyć klucza Run w rejestrze', 'Zapis do rejestru nie powiódł się',
        'Usunięcie wartości rejestru nie powiodło się',
    ]),
]


# 关于对话框字段（菜单项、作者标签、仓库标签、确定按钮），与 DATA 顺序一致
ABOUT = [
    ('关于 AutoPacker', '作者', '项目地址', '确定'),
    ('關於 AutoPacker', '作者', '專案網址', '確定'),
    ('About AutoPacker', 'Author', 'Repository', 'OK'),
    ('About AutoPacker', 'Author', 'Repository', 'OK'),
    ('Acerca de AutoPacker', 'Autor', 'Repositorio', 'Aceptar'),
    ('Acerca de AutoPacker', 'Autor', 'Repositorio', 'Aceptar'),
    ('Acerca do AutoPacker', 'Autor', 'Repositório', 'OK'),
    ('Sobre o AutoPacker', 'Autor', 'Repositório', 'OK'),
    ("À propos d'AutoPacker", 'Auteur', 'Dépôt', 'OK'),
    ("À propos d'AutoPacker", 'Auteur', 'Dépôt', 'OK'),
    ('Über AutoPacker', 'Autor', 'Projektseite', 'OK'),
    ('Über AutoPacker', 'Autor', 'Projektseite', 'OK'),
    ('AutoPacker について', '作者', 'リポジトリ', 'OK'),
    ('О программе AutoPacker', 'Автор', 'Репозиторий', 'OK'),
    ('حول AutoPacker', 'المؤلف', 'المستودع', 'موافق'),
    ('Tentang AutoPacker', 'Penulis', 'Repositori', 'OK'),
    ('Perihal AutoPacker', 'Penulis', 'Repositori', 'OK'),
    ('AutoPacker 정보', '작성자', '저장소', '확인'),
    ('Informazioni su AutoPacker', 'Autore', 'Repository', 'OK'),
    ('Over AutoPacker', 'Auteur', 'Repository', 'OK'),
    ('Over AutoPacker', 'Auteur', 'Repository', 'OK'),
    ('Giới thiệu AutoPacker', 'Tác giả', 'Kho lưu trữ', 'OK'),
    ('O programie AutoPacker', 'Autor', 'Repozytorium', 'OK'),
]


def wlit(s: str) -> str:
    """转义为 C++ 宽字符串字面量，非 ASCII 用 \\uXXXX。"""
    out = ['L"']
    for ch in s:
        o = ord(ch)
        if ch == '\\':
            out.append('\\\\')
        elif ch == '"':
            out.append('\\"')
        elif 0x20 <= o <= 0x7E:
            out.append(ch)
        elif o <= 0xFFFF:
            out.append('\\u%04X' % o)
        else:
            o -= 0x10000
            out.append('\\u%04X\\u%04X' % (0xD800 + (o >> 10), 0xDC00 + (o & 0x3FF)))
    out.append('"')
    return ''.join(out)


def validate(data):
    import re
    assert len(data) == 23, '需要 23 个语言变体，实际 %d' % len(data)
    tags = [d[0] for d in data]
    assert len(set(tags)) == 23, '语言标签重复'
    assert set(PICK_LABELS.keys()) == set(tags), 'PICK_LABELS 标签与 DATA 不一致'
    for tag, pair in PICK_LABELS.items():
        assert len(pair) == len(EXTRA_FIELDS), '%s 浏览菜单字段数不符' % tag
    ph = re.compile(r'%[-+ #0]*\d*(?:\.\d+)?([a-zA-Z])')
    def types(vals):
        return ph.findall('|'.join(vals))
    base = types(data[0][5])
    for tag, lcid, name, rtl, font, vals in data:
        assert len(vals) == 65, '%s 字段数 %d != 65' % (tag, len(vals))
        assert lcid and font, '%s 缺少 lcid/font' % tag
        got = types(vals)
        assert got == base, '%s 占位符类型序列不一致: %s != %s' % (tag, got, base)
        if tag == 'de-CH':
            bad = [v for v in vals if '\u00df' in v]
            assert not bad, 'de-CH 含 ß: %s' % bad
    print('校验通过：23 语言 × 65 字段，占位符一致，de-CH 无 ß')


def gen_header(data, out_dir):
    lines = [
        '#pragma once',
        '// Auto-generated from gen_sources.py - do not edit',
        '#include <windows.h>',
        '',
        'struct LocaleInfo {',
        '    LPCWSTR tag, name, font;',
        '    WORD    lcid;',
        '    BOOL    rtl;',
    ]
    lines += ['    LPCWSTR %s;' % f for f in (FIELDS + EXTRA_FIELDS)]
    lines += ['};', '', 'static const LocaleInfo g_locales[] = {']
    for tag, lcid, name, rtl, font, vals in data:
        head = ', '.join(wlit(v) for v in (tag, name, font))
        extra = PICK_LABELS[tag]
        lines.append('    { %s, 0x%s, %s, %s },' % (
            head, lcid, 'TRUE' if rtl else 'FALSE',
            ', '.join(wlit(v) for v in (tuple(vals) + extra))))
    lines += [
        '};',
        'static const int g_localeCount = sizeof(g_locales) / sizeof(g_locales[0]);',
        '',
        'struct AboutInfo { LPCWSTR menu, author, repo, ok; };',
        'static const AboutInfo g_about[] = {',
    ]
    for a in ABOUT:
        lines.append('    { %s },' % ', '.join(wlit(v) for v in a))
    lines += [
        '};',
        'static const wchar_t APP_AUTHOR[] = %s;' % wlit(AUTHOR),
        'static const wchar_t APP_REPO[]   = %s;' % wlit(REPO),
        '',
    ]
    p = os.path.join(out_dir, 'Locales.h')
    open(p, 'w', encoding='ascii').write('\n'.join(lines) + '\n')
    return p


def gen_json(data, out_dir):
    arr = []
    for tag, lcid, name, rtl, font, vals in data:
        obj = {'tag': tag, 'lcid': lcid, 'name': name, 'rtl': bool(rtl), 'font': font}
        obj.update(zip(FIELDS, vals))
        obj.update(zip(EXTRA_FIELDS, PICK_LABELS[tag]))
        arr.append(obj)
    p = os.path.join(out_dir, 'locales.json')
    with open(p, 'w', encoding='utf-8') as f:
        json.dump(arr, f, ensure_ascii=False, indent=2)
        f.write('\n')
    return p


def gen_version_rc(data, out_dir):
    """生成 RT_VERSION 资源，含作者与仓库链接（多语言块）。"""
    seen = set()
    blocks, trans = [], []
    for tag, lcid, name, rtl, font, vals in data:
        if lcid in seen:
            continue
        seen.add(lcid)
        trans.append('0x%s, 1200' % lcid)
        def rc(s):
            return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'
        # windres 生成 Unicode 码页为 04B0，块名必须与之匹配
        bl = ['    BLOCK "%s-04B0"' % lcid, '    BEGIN']
        for k, v in (
            ('CompanyName', AUTHOR), ('FileDescription', 'AutoPacker'),
            ('FileVersion', '1.0.0.0'), ('InternalName', 'AutoPacker'),
            ('LegalCopyright', 'Copyright (C) %s' % AUTHOR),
            ('OriginalFilename', 'AutoPacker_cpp.exe'), ('ProductName', 'AutoPacker'),
            ('ProductVersion', '1.0.0.0'), ('Author', AUTHOR), ('Comments', REPO),
            ('PrivateBuild', REPO),
        ):
            bl.append('        VALUE %s, %s' % (rc(k), rc(v)))
        bl.append('    END')
        blocks.append('\n'.join(bl))
    rc_text = '\r\n'.join([
        '#pragma code_page(65001)', '#include <winver.h>', '',
        'VS_VERSION_INFO VERSIONINFO', ' FILEVERSION 1, 0, 0, 0',
        ' PRODUCTVERSION 1, 0, 0, 0', ' FILEFLAGSMASK 0x3fL', ' FILEFLAGS 0x0L',
        ' FILEOS 0x40004L', ' FILETYPE 0x1L', ' FILESUBTYPE 0x0L', 'BEGIN',
        '    BLOCK "StringFileInfo"', '    BEGIN', '\n'.join(blocks), '    END',
        '    BLOCK "VarFileInfo"', '    BEGIN',
        '        VALUE "Translation", ' + ', '.join(trans), '    END', 'END', '',
    ])
    p = os.path.join(out_dir, 'autopacker_version.rc')
    open(p, 'wb').write(rc_text.encode('utf-8'))
    return p, len(seen)


if __name__ == '__main__':
    validate(DATA)
    print('生成:', gen_header(DATA, HERE))
    print('生成:', gen_json(DATA, HERE))
    v, n = gen_version_rc(DATA, HERE)
    print('生成:', v, '(%d 组版本语言块)' % n)
