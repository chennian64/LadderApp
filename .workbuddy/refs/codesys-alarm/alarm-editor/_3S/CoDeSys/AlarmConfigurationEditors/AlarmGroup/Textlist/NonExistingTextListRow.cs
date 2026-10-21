using System;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Textlist;

internal sealed class NonExistingTextListRow : ITextListRowAdapter
{
	private string _stID;

	public TextListRowState State => TextListRowState.NotExisting;

	public string ID
	{
		get
		{
			return _stID;
		}
		set
		{
			throw new InvalidOperationException("NonExistingTextListRow.ID does not have write access");
		}
	}

	public string Default
	{
		get
		{
			return string.Format(Strings.TextListRowIDNotFound_Error, _stID);
		}
		set
		{
			throw new InvalidOperationException("NonExistingTextListRow.Default does not have write access");
		}
	}

	internal NonExistingTextListRow(string stID)
	{
		_stID = stID;
	}
}
