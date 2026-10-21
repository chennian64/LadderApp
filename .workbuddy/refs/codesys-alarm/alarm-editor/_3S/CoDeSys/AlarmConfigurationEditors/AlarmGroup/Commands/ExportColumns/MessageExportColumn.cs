using System.Diagnostics;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Commands.ExportColumns;

[DebuggerDisplay("{ColumnHeader}")]
internal sealed class MessageExportColumn : IExportColumn
{
	internal const int DEFAULT_MESSAGE = 1;

	internal const string DEFAULT_LANGUAGE = "";

	private int _iWhichMessage;

	private string _stLanguage;

	public EExportColumns ColumnType
	{
		get
		{
			if (1 == _iWhichMessage)
			{
				return EExportColumns.Message;
			}
			return (EExportColumns)(19 + (_iWhichMessage - 2));
		}
	}

	public string ColumnHeader
	{
		get
		{
			if (string.IsNullOrEmpty(_stLanguage))
			{
				return ColumnType.ToString();
			}
			return $"{ColumnType.ToString()}_{_stLanguage}";
		}
	}

	public object Data => new MessageSpecification(_iWhichMessage, _stLanguage);

	internal MessageExportColumn(int iWhichMessage, string stLanguage)
	{
		_iWhichMessage = iWhichMessage;
		_stLanguage = stLanguage;
	}
}
