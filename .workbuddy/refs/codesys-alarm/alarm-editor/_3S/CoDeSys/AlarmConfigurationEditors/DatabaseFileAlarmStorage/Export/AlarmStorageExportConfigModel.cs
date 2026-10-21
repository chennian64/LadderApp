using System;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;

namespace _3S.CoDeSys.AlarmConfigurationEditors.DatabaseFileAlarmStorage.Export;

internal sealed class AlarmStorageExportConfigModel
{
	private string _stExportFile;

	private string _stSeparator;

	private bool _bEmptyTable;

	private long _lMinTimestamp;

	private long _lMaxTimestamp;

	private long _lTimestampFrom;

	private long _lTimestampTo;

	private bool _bExportAll;

	private bool _bAscending;

	private bool _bFormattedOutput;

	private string _stLanguage;

	private string _stRealFormat;

	private string _stDateFormat;

	private string _stTimeFormat;

	private bool _bLocalTime;

	internal string ExportFile
	{
		get
		{
			return _stExportFile;
		}
		set
		{
			_stExportFile = value;
		}
	}

	internal string Separator
	{
		get
		{
			return _stSeparator;
		}
		set
		{
			_stSeparator = value;
		}
	}

	internal bool EmptyTable
	{
		get
		{
			return _bEmptyTable;
		}
		set
		{
			_bEmptyTable = value;
		}
	}

	internal long MinTimestamp
	{
		get
		{
			return _lMinTimestamp;
		}
		set
		{
			_lMinTimestamp = value;
		}
	}

	internal long MaxTimestamp
	{
		get
		{
			return _lMaxTimestamp;
		}
		set
		{
			_lMaxTimestamp = value;
		}
	}

	internal long TimestampFrom
	{
		get
		{
			return _lTimestampFrom;
		}
		set
		{
			_lTimestampFrom = value;
		}
	}

	internal long TimestampTo
	{
		get
		{
			return _lTimestampTo;
		}
		set
		{
			_lTimestampTo = value;
		}
	}

	internal bool ExportAll
	{
		get
		{
			return _bExportAll;
		}
		set
		{
			_bExportAll = value;
		}
	}

	internal bool Ascending
	{
		get
		{
			return _bAscending;
		}
		set
		{
			_bAscending = value;
		}
	}

	internal bool FormattedOutput
	{
		get
		{
			return _bFormattedOutput;
		}
		set
		{
			_bFormattedOutput = value;
		}
	}

	internal string Language
	{
		get
		{
			return _stLanguage;
		}
		set
		{
			_stLanguage = value;
		}
	}

	internal string RealFormat
	{
		get
		{
			return _stRealFormat;
		}
		set
		{
			_stRealFormat = value;
		}
	}

	internal string DateFormat
	{
		get
		{
			return _stDateFormat;
		}
		set
		{
			_stDateFormat = value;
		}
	}

	internal string TimeFormat
	{
		get
		{
			return _stTimeFormat;
		}
		set
		{
			_stTimeFormat = value;
		}
	}

	internal bool LocalTime
	{
		get
		{
			return _bLocalTime;
		}
		set
		{
			_bLocalTime = value;
		}
	}

	internal static string TimestampToString(long lTimestamp)
	{
		return Utils.ConvertToDateTime(lTimestamp).ToString("yyyy.MM.dd HH:mm:ss");
	}

	internal static long StringToTimestamp(string stTimestamp)
	{
		return Utils.ConvertFromDateTime(DateTime.Parse(stTimestamp));
	}
}
