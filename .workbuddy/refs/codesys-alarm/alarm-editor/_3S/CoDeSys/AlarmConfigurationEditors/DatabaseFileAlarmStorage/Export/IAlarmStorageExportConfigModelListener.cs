namespace _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage.Export;

internal interface IAlarmStorageExportConfigModelListener
{
	void SetEnabled(EditorPosition position, bool bEnable);

	void ShowError(EditorPosition editorPosition, string stErrorMsg);

	void ShowExportFile(string stExportFile);

	void ShowMinMaxTimestampRange(long lMinTimestamp, long lMaxTimestamp, long lFromTimestamp, long lToTimestamp);

	void ShowExportAll(bool bExportAll);

	void ShowSortAscending(bool bSortAscending);

	void ShowSeparator(string stSeparator);

	void ShowLanguages(string[] stLanguages);

	void ShowLanguage(string stLanguage);

	void ShowFormattedOutput(bool bFormattedOutput);

	void ShowRealFormat(string stRealFormat);

	void ShowDateFormat(string stDateFormat);

	void ShowTimeFormat(string stTimeFormat);

	void ShowLocalTime(bool bLocalTime);
}
