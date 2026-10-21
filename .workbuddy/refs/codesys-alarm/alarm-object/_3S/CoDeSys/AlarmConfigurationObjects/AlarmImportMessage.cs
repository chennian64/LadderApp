using System;
using _3S.CoDeSys.Core.Messages;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

internal sealed class AlarmImportMessage : IMessage
{
	private string _stMessage;

	private Severity _eSeverity;

	private int _iRow;

	private int _iColumn;

	public int ProjectHandle => -1;

	public Guid ObjectGuid => Guid.Empty;

	public long Position => 0L;

	public short PositionOffset => 0;

	public short Length => 0;

	public string Text
	{
		get
		{
			string text = string.Empty;
			if (0 <= _iRow && 0 <= _iColumn)
			{
				text = $" ({Strings.ImportRow_Text}: {_iRow}, {Strings.ImportColumn_Text}: {_iColumn})";
			}
			else if (0 <= _iRow)
			{
				text = $" ({Strings.ImportRow_Text}: {_iRow})";
			}
			else if (0 <= _iColumn)
			{
				text = $" ({Strings.ImportColumn_Text}: {_iColumn})";
			}
			return _stMessage + text;
		}
	}

	public Severity Severity => _eSeverity;

	internal AlarmImportMessage(string stMessage, Severity eSeverity, int iRow, int iColumn, int iColumnOffset)
		: this(stMessage, eSeverity, iRow, iColumn + iColumnOffset)
	{
	}//IL_0002: Unknown result type (might be due to invalid IL or missing references)


	internal AlarmImportMessage(string stMessage, Severity eSeverity, int iRow, int iColumn)
	{
		//IL_000e: Unknown result type (might be due to invalid IL or missing references)
		//IL_000f: Unknown result type (might be due to invalid IL or missing references)
		_stMessage = stMessage;
		_eSeverity = eSeverity;
		_iRow = iRow + 1;
		_iColumn = iColumn + 1;
	}
}
