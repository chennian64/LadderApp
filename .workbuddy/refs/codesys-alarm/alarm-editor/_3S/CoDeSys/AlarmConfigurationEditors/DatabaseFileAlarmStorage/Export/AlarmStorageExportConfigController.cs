using System;
using System.Collections.Generic;
using System.IO;
using System.Windows.Forms;
using _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage.Commands;
using _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage.Service;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Online;
using _3S.CoDeSys.Core.Options;
using _3S.CoDeSys.ObjectManagerUtilities;
using _3S.CoDeSys.TextList;
using _3S.CoDeSys.UtilitiesContrib;

namespace _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage.Export;

internal sealed class AlarmStorageExportConfigController : IAlarmStorageExportConfigViewListener
{
	private static readonly string SUB_KEY = "{5C8716D1-91FF-4864-B66A-D82DF8483F38}";

	private static readonly string KEY_EXPORT_FILE = "LastAlarmStorageExportFile";

	private static readonly string KEY_EXPORT_ALL = "ExportAll";

	private static readonly string KEY_TIMESTAMP_FROM = "TimestampFrom";

	private static readonly string KEY_TIMESTAMP_TO = "TimestampTo";

	private static readonly string KEY_SORTING = "Sorting";

	private static readonly string KEY_FORMATTED_OUTPUT = "FormattedOutput";

	private static readonly string KEY_LANGUAGE = "Language";

	private static readonly string KEY_REAL_FORMAT = "RealFormat";

	private static readonly string KEY_DATE_FORMAT = "DateFormat";

	private static readonly string KEY_TIME_FORMAT = "TimeFormat";

	private static readonly string KEY_SEPARATOR = "Separator";

	private static readonly string KEY_LOCALTIME = "LocalTime";

	private IAlarmStorageExportConfigModelListener _alarmStorageExportConfigModelListener;

	private AlarmStorageExportConfigModel _alarmStorageExportConfigModel;

	private IOnlineDevice _onlineDevice;

	private IMetaObjectStub _mosAppl;

	private static IOptionKey OptionKey => APEnvironment.OptionStorage.GetRootKey((OptionRoot)4).CreateSubKey(SUB_KEY);

	public AlarmStorageExportConfigModel Model => _alarmStorageExportConfigModel;

	internal AlarmStorageExportConfigController(IAlarmStorageExportConfigModelListener alarmStorageExportConfigModelListener, IOnlineDevice onlineDevice, IMetaObjectStub mosAppl)
	{
		_alarmStorageExportConfigModelListener = alarmStorageExportConfigModelListener;
		_onlineDevice = onlineDevice;
		_mosAppl = mosAppl;
		_alarmStorageExportConfigModel = new AlarmStorageExportConfigModel();
		FillModel();
	}

	private string GetSetting(string stOptionKey, string stDefaultValue)
	{
		string text = null;
		if (OptionKey.HasValue(stOptionKey, typeof(string)))
		{
			text = OptionKey[stOptionKey] as string;
		}
		if (string.IsNullOrEmpty(text))
		{
			return stDefaultValue;
		}
		return text;
	}

	private bool GetSetting(string stOptionKey, bool bDefaultValue)
	{
		if (OptionKey.HasValue(stOptionKey, typeof(bool)))
		{
			return (bool)OptionKey[stOptionKey];
		}
		return bDefaultValue;
	}

	private long GetSetting(string stOptionKey, long lDefaultValue)
	{
		if (OptionKey.HasValue(stOptionKey, typeof(long)))
		{
			return (long)OptionKey[stOptionKey];
		}
		return lDefaultValue;
	}

	private void FillModel()
	{
		_alarmStorageExportConfigModel.Separator = GetSetting(KEY_SEPARATOR, CsvExportCommand.DefaultSeparator);
		if (!CsvExportCommand.IsValidSeparator(_alarmStorageExportConfigModel.Separator))
		{
			_alarmStorageExportConfigModel.Separator = CsvExportCommand.DefaultSeparator;
		}
		_alarmStorageExportConfigModel.ExportFile = GetSetting(KEY_EXPORT_FILE, string.Empty);
		_alarmStorageExportConfigModel.ExportAll = GetSetting(KEY_EXPORT_ALL, bDefaultValue: true);
		_alarmStorageExportConfigModel.Ascending = GetSetting(KEY_SORTING, bDefaultValue: true);
		_alarmStorageExportConfigModel.FormattedOutput = GetSetting(KEY_FORMATTED_OUTPUT, bDefaultValue: true);
		_alarmStorageExportConfigModel.Language = GetSetting(KEY_LANGUAGE, string.Empty);
		_alarmStorageExportConfigModel.RealFormat = GetSetting(KEY_REAL_FORMAT, CsvExportCommand.DefaultRealFormat);
		_alarmStorageExportConfigModel.DateFormat = GetSetting(KEY_DATE_FORMAT, CsvExportCommand.DefaultDateFormat);
		_alarmStorageExportConfigModel.TimeFormat = GetSetting(KEY_TIME_FORMAT, CsvExportCommand.DefaultTimeFormat);
		_alarmStorageExportConfigModel.LocalTime = GetSetting(KEY_LOCALTIME, bDefaultValue: true);
		_alarmStorageExportConfigModel.TimestampFrom = GetSetting(KEY_TIMESTAMP_FROM, 0L);
		_alarmStorageExportConfigModel.TimestampTo = GetSetting(KEY_TIMESTAMP_TO, 0L);
	}

	private string GetFilenameToExport(string stLastFilePath)
	{
		string result = null;
		using (SaveFileDialog saveFileDialog = new SaveFileDialog())
		{
			saveFileDialog.Filter = Strings.AlarmStorageExportFileFilterCsv_Text;
			saveFileDialog.Title = Strings.AlarmStorageExportTitle_Text;
			saveFileDialog.DefaultExt = "csv";
			saveFileDialog.CheckFileExists = false;
			if (string.IsNullOrEmpty(stLastFilePath))
			{
				saveFileDialog.InitialDirectory = Environment.GetFolderPath(Environment.SpecialFolder.Personal);
			}
			else if (Path.GetExtension(stLastFilePath) == ".csv")
			{
				saveFileDialog.FileName = stLastFilePath;
			}
			else
			{
				try
				{
					saveFileDialog.InitialDirectory = Path.GetDirectoryName(stLastFilePath);
				}
				catch
				{
					saveFileDialog.InitialDirectory = Environment.GetFolderPath(Environment.SpecialFolder.Personal);
				}
			}
			if (DialogResult.OK == saveFileDialog.ShowDialog((IWin32Window)APEnvironment.FrameForm))
			{
				result = saveFileDialog.FileName;
			}
		}
		return result;
	}

	private void GetMinMaxTimestamps(out long lMinTimestamp, out long lMaxTimestamp, out bool bEmptyTable)
	{
		AlarmStorageServiceClient alarmStorageServiceClient = new AlarmStorageServiceClient();
		alarmStorageServiceClient.Initialize(_onlineDevice, _mosAppl);
		int iCountAlarms = 0;
		alarmStorageServiceClient.GetMinMaxTimestamps(out lMinTimestamp, out lMaxTimestamp, out iCountAlarms, out bEmptyTable);
	}

	private string[] GetLanguages()
	{
		List<string> list = new List<string>();
		list.Add(string.Empty);
		if (_mosAppl != null)
		{
			Dictionary<string, object> dictionary = new Dictionary<string, object>();
			List<IObject> allObjects = ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(_mosAppl.ProjectHandle, typeof(IAlarmConfigurationObject), _mosAppl.ObjectGuid);
			if (1 == allObjects.Count)
			{
				foreach (IObject allObject in ((IObjectManagerUtilities)APEnvironment.ObjectMgrUtilities).GetAllObjects(_mosAppl.ProjectHandle, typeof(ITextListObject), allObjects[0].MetaObject.ObjectGuid))
				{
					foreach (object language in ((ITextListObject)((allObject is ITextListObject) ? allObject : null)).Languages)
					{
						string text = language as string;
						if (!string.IsNullOrEmpty(text) && !dictionary.ContainsKey(text))
						{
							dictionary.Add(text, null);
						}
					}
				}
			}
			list.AddRange(dictionary.Keys);
		}
		return list.ToArray();
	}

	private void Validate()
	{
		bool bEnable = true;
		string stErrorMsg = string.Empty;
		string stErrorMsg2 = string.Empty;
		string stErrorMsg3 = string.Empty;
		string stErrorMsg4 = string.Empty;
		string stErrorMsg5 = string.Empty;
		string stErrorMsg6 = string.Empty;
		if (_alarmStorageExportConfigModel.EmptyTable)
		{
			bEnable = false;
			stErrorMsg = Strings.AlarmStorageExportEmptyStorage_Error;
		}
		if (string.IsNullOrEmpty(_alarmStorageExportConfigModel.ExportFile))
		{
			bEnable = false;
			stErrorMsg2 = Strings.AlarmStorageExportNoExportFile_Error;
		}
		if (_alarmStorageExportConfigModel.TimestampFrom >= _alarmStorageExportConfigModel.TimestampTo && !_alarmStorageExportConfigModel.ExportAll)
		{
			bEnable = false;
			stErrorMsg3 = Strings.AlarmStorageExportInvalidTimestampRange2_Error;
		}
		string separator = _alarmStorageExportConfigModel.Separator;
		if (_alarmStorageExportConfigModel.RealFormat.Contains(separator))
		{
			bEnable = false;
			stErrorMsg4 = Strings.AlarmStorageExportPotentialFormatStringConflict_Error;
		}
		if (_alarmStorageExportConfigModel.DateFormat.Contains(separator))
		{
			bEnable = false;
			stErrorMsg5 = Strings.AlarmStorageExportPotentialFormatStringConflict_Error;
		}
		if (_alarmStorageExportConfigModel.TimeFormat.Contains(separator))
		{
			bEnable = false;
			stErrorMsg6 = Strings.AlarmStorageExportPotentialFormatStringConflict_Error;
		}
		_alarmStorageExportConfigModelListener.ShowError(EditorPosition.ExportRange, stErrorMsg);
		_alarmStorageExportConfigModelListener.ShowError(EditorPosition.ExportFile, stErrorMsg2);
		_alarmStorageExportConfigModelListener.ShowError(EditorPosition.TimestampFrom, stErrorMsg3);
		_alarmStorageExportConfigModelListener.ShowError(EditorPosition.RealFormat, stErrorMsg4);
		_alarmStorageExportConfigModelListener.ShowError(EditorPosition.DateFormat, stErrorMsg5);
		_alarmStorageExportConfigModelListener.ShowError(EditorPosition.TimeFormat, stErrorMsg6);
		_alarmStorageExportConfigModelListener.SetEnabled(EditorPosition.Ok, bEnable);
	}

	private void SetEnabled()
	{
		bool bEnable = !_alarmStorageExportConfigModel.ExportAll;
		_alarmStorageExportConfigModelListener.SetEnabled(EditorPosition.TimestampFrom, bEnable);
		_alarmStorageExportConfigModelListener.SetEnabled(EditorPosition.TimestampTo, bEnable);
		bool formattedOutput = _alarmStorageExportConfigModel.FormattedOutput;
		_alarmStorageExportConfigModelListener.SetEnabled(EditorPosition.Language, formattedOutput);
		_alarmStorageExportConfigModelListener.SetEnabled(EditorPosition.RealFormat, formattedOutput);
		_alarmStorageExportConfigModelListener.SetEnabled(EditorPosition.DateFormat, formattedOutput);
		_alarmStorageExportConfigModelListener.SetEnabled(EditorPosition.TimeFormat, formattedOutput);
		_alarmStorageExportConfigModelListener.SetEnabled(EditorPosition.FormattingOptions, formattedOutput);
		_alarmStorageExportConfigModelListener.SetEnabled(EditorPosition.LocalTime, formattedOutput);
		Validate();
	}

	public void Initialize()
	{
		long lMinTimestamp = 0L;
		long lMaxTimestamp = 0L;
		bool bEmptyTable = false;
		GetMinMaxTimestamps(out lMinTimestamp, out lMaxTimestamp, out bEmptyTable);
		_alarmStorageExportConfigModel.EmptyTable = bEmptyTable;
		_alarmStorageExportConfigModel.MinTimestamp = lMinTimestamp;
		_alarmStorageExportConfigModel.MaxTimestamp = lMaxTimestamp;
		string[] languages = GetLanguages();
		_alarmStorageExportConfigModelListener.ShowSeparator(_alarmStorageExportConfigModel.Separator);
		_alarmStorageExportConfigModelListener.ShowExportFile(_alarmStorageExportConfigModel.ExportFile);
		if (!bEmptyTable)
		{
			bool num = lMinTimestamp <= _alarmStorageExportConfigModel.TimestampFrom && _alarmStorageExportConfigModel.TimestampFrom <= lMaxTimestamp;
			bool flag = lMinTimestamp <= _alarmStorageExportConfigModel.TimestampTo && _alarmStorageExportConfigModel.TimestampTo <= lMaxTimestamp;
			if (!(num && flag))
			{
				_alarmStorageExportConfigModel.TimestampFrom = lMinTimestamp;
				_alarmStorageExportConfigModel.TimestampTo = lMaxTimestamp;
			}
			_alarmStorageExportConfigModelListener.ShowMinMaxTimestampRange(lMinTimestamp, lMaxTimestamp, _alarmStorageExportConfigModel.TimestampFrom, _alarmStorageExportConfigModel.TimestampTo);
		}
		_alarmStorageExportConfigModelListener.ShowExportAll(_alarmStorageExportConfigModel.ExportAll);
		_alarmStorageExportConfigModelListener.ShowSortAscending(_alarmStorageExportConfigModel.Ascending);
		_alarmStorageExportConfigModelListener.ShowLanguages(languages);
		_alarmStorageExportConfigModelListener.ShowLanguage(_alarmStorageExportConfigModel.Language);
		_alarmStorageExportConfigModelListener.ShowFormattedOutput(_alarmStorageExportConfigModel.FormattedOutput);
		_alarmStorageExportConfigModelListener.ShowRealFormat(_alarmStorageExportConfigModel.RealFormat);
		_alarmStorageExportConfigModelListener.ShowDateFormat(_alarmStorageExportConfigModel.DateFormat);
		_alarmStorageExportConfigModelListener.ShowTimeFormat(_alarmStorageExportConfigModel.TimeFormat);
		_alarmStorageExportConfigModelListener.ShowLocalTime(_alarmStorageExportConfigModel.LocalTime);
		SetEnabled();
	}

	public void ExportFileChanged(string stExportFile)
	{
		_alarmStorageExportConfigModel.ExportFile = stExportFile;
		Validate();
	}

	public void SelectExportFile()
	{
		string exportFile = _alarmStorageExportConfigModel.ExportFile;
		string filenameToExport = GetFilenameToExport(exportFile);
		if (!string.IsNullOrEmpty(filenameToExport))
		{
			_alarmStorageExportConfigModel.ExportFile = filenameToExport;
			_alarmStorageExportConfigModelListener.ShowExportFile(_alarmStorageExportConfigModel.ExportFile);
		}
		Validate();
	}

	public void TimestampFromChanged(long lTimestamp)
	{
		_alarmStorageExportConfigModel.TimestampFrom = lTimestamp;
		Validate();
	}

	public void TimestampToChanged(long lTimestamp)
	{
		_alarmStorageExportConfigModel.TimestampTo = lTimestamp;
		Validate();
	}

	public void SeparatorChanged(string stSeparator)
	{
		_alarmStorageExportConfigModel.Separator = stSeparator;
		Validate();
	}

	public void ExportAllChanged(bool bExportAll)
	{
		_alarmStorageExportConfigModel.ExportAll = bExportAll;
		if (bExportAll && !_alarmStorageExportConfigModel.EmptyTable)
		{
			_alarmStorageExportConfigModel.TimestampFrom = _alarmStorageExportConfigModel.MinTimestamp;
			_alarmStorageExportConfigModel.TimestampTo = _alarmStorageExportConfigModel.MaxTimestamp;
			_alarmStorageExportConfigModelListener.ShowMinMaxTimestampRange(_alarmStorageExportConfigModel.MinTimestamp, _alarmStorageExportConfigModel.MaxTimestamp, _alarmStorageExportConfigModel.TimestampFrom, _alarmStorageExportConfigModel.TimestampTo);
		}
		SetEnabled();
	}

	public void SortAscendingChanged(bool bSortAscending)
	{
		_alarmStorageExportConfigModel.Ascending = bSortAscending;
		Validate();
	}

	public void LanguageChanged(string stLanguage)
	{
		_alarmStorageExportConfigModel.Language = stLanguage;
		Validate();
	}

	public void FormattedOutputChanged(bool bFormattedOutput)
	{
		_alarmStorageExportConfigModel.FormattedOutput = bFormattedOutput;
		SetEnabled();
	}

	public void RealFormatChanged(string stRealFormat)
	{
		_alarmStorageExportConfigModel.RealFormat = stRealFormat;
		Validate();
	}

	public void DateFormatChanged(string stDateFormat)
	{
		_alarmStorageExportConfigModel.DateFormat = stDateFormat;
		Validate();
	}

	public void TimeFormatChanged(string stTimeFormat)
	{
		_alarmStorageExportConfigModel.TimeFormat = stTimeFormat;
		Validate();
	}

	public void LocalTimeChanged(bool bLocalTime)
	{
		_alarmStorageExportConfigModel.LocalTime = bLocalTime;
	}

	public bool OkClicked()
	{
		bool flag = true;
		string stErrorMsg = string.Empty;
		string stErrorMsg2 = string.Empty;
		string stErrorMsg3 = string.Empty;
		try
		{
			new PrintFImplementation(_alarmStorageExportConfigModel.RealFormat).Printf(Math.PI);
		}
		catch
		{
			flag = false;
			stErrorMsg = Strings.AlarmStorageExportInvalidRealFormat_Error;
		}
		try
		{
			DateTime.Now.ToString(_alarmStorageExportConfigModel.DateFormat);
		}
		catch
		{
			flag = false;
			stErrorMsg2 = Strings.AlarmStorageExportInvalidDateFormat_Error;
		}
		try
		{
			DateTime.Now.ToString(_alarmStorageExportConfigModel.TimeFormat);
		}
		catch
		{
			flag = false;
			stErrorMsg3 = Strings.AlarmStorageExportInvalidTimeFormat_Error;
		}
		if (flag)
		{
			OptionKey[KEY_EXPORT_FILE] = _alarmStorageExportConfigModel.ExportFile;
			OptionKey[KEY_EXPORT_ALL] = _alarmStorageExportConfigModel.ExportAll;
			OptionKey[KEY_TIMESTAMP_FROM] = _alarmStorageExportConfigModel.TimestampFrom;
			OptionKey[KEY_TIMESTAMP_TO] = _alarmStorageExportConfigModel.TimestampTo;
			OptionKey[KEY_SORTING] = _alarmStorageExportConfigModel.Ascending;
			OptionKey[KEY_FORMATTED_OUTPUT] = _alarmStorageExportConfigModel.FormattedOutput;
			OptionKey[KEY_LANGUAGE] = _alarmStorageExportConfigModel.Language;
			OptionKey[KEY_REAL_FORMAT] = _alarmStorageExportConfigModel.RealFormat;
			OptionKey[KEY_DATE_FORMAT] = _alarmStorageExportConfigModel.DateFormat;
			OptionKey[KEY_TIME_FORMAT] = _alarmStorageExportConfigModel.TimeFormat;
			OptionKey[KEY_SEPARATOR] = _alarmStorageExportConfigModel.Separator;
			OptionKey[KEY_LOCALTIME] = _alarmStorageExportConfigModel.LocalTime;
		}
		else
		{
			_alarmStorageExportConfigModelListener.ShowError(EditorPosition.RealFormat, stErrorMsg);
			_alarmStorageExportConfigModelListener.ShowError(EditorPosition.DateFormat, stErrorMsg2);
			_alarmStorageExportConfigModelListener.ShowError(EditorPosition.TimeFormat, stErrorMsg3);
		}
		return flag;
	}
}
