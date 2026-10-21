#define DEBUG
using System.Diagnostics;
using _3S.CoDeSys.TextList;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Textlist;

internal sealed class DefaultTextListRowAdapter : ITextListRowAdapter
{
	private ITextListRow _textListRow;

	public TextListRowState State => TextListRowState.Existing;

	public string ID
	{
		get
		{
			return _textListRow.ID;
		}
		set
		{
			_textListRow.ID = value;
		}
	}

	public string Default
	{
		get
		{
			return _textListRow.Default;
		}
		set
		{
			_textListRow.Default = value;
		}
	}

	internal DefaultTextListRowAdapter(ITextListRow textListRow)
	{
		Debug.Assert(textListRow != null, "DefaultTextListRowAdapter needs a valid ITextListRow instance");
		_textListRow = textListRow;
	}
}
