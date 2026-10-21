namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Textlist;

internal sealed class ModifiedTextListRowAdapter : ITextListRowAdapter
{
	private string _stID;

	private string _stText;

	public TextListRowState State => TextListRowState.Modified;

	public string ID
	{
		get
		{
			return _stID;
		}
		set
		{
			_stID = value;
		}
	}

	public string Default
	{
		get
		{
			return _stText;
		}
		set
		{
			_stText = value;
		}
	}

	internal ModifiedTextListRowAdapter(string stID, string stText)
	{
		_stID = stID;
		_stText = stText;
	}
}
