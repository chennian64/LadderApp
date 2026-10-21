namespace _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage.Export;

internal interface IAlarmStorageExportConfigViewListener
{
	AlarmStorageExportConfigModel Model { get; }

	void Initialize();

	void ExportFileChanged(string stExportFile);

	void SelectExportFile();

	void TimestampFromChanged(long lTimestamp);

	void TimestampToChanged(long lTimestamp);

	void SeparatorChanged(string stSeparator);

	void ExportAllChanged(bool bExportAll);

	void SortAscendingChanged(bool bSortAscending);

	void LanguageChanged(string stLanguage);

	void FormattedOutputChanged(bool bFormattedOutput);

	void RealFormatChanged(string stRealFormat);

	void DateFormatChanged(string stDateFormat);

	void TimeFormatChanged(string stTimeFormat);

	void LocalTimeChanged(bool bLocalTime);

	bool OkClicked();
}
