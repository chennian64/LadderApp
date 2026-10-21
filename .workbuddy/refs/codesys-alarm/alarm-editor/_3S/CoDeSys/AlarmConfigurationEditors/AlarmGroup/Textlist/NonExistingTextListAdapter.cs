using System;
using _3S.CoDeSys.TextList;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Textlist;

internal sealed class NonExistingTextListAdapter : ITextListAdapter
{
	private string _stTextListName;

	public string Name => string.Format(Strings.TextListNotFound_Error, _stTextListName);

	public string TechnicalName => _stTextListName;

	public bool Available => false;

	public ITextListObject TextListObject => null;

	internal NonExistingTextListAdapter(string stTextListName)
	{
		_stTextListName = stTextListName;
	}

	public bool ContainsId(string stID)
	{
		return true;
	}

	public bool AddId(string stID)
	{
		throw new InvalidOperationException("NonExistingTextListAdapter.AddId cannot be called");
	}

	public bool RemoveId(string stID)
	{
		throw new InvalidOperationException("NonExistingTextListAdapter.RemoveId cannot be called");
	}

	public bool RenameId(string stOldID, string stNewID)
	{
		throw new InvalidOperationException("NonExistingTextListAdapter.RenameId cannot be called");
	}

	public void SetText(string stID, string stText)
	{
		throw new InvalidOperationException("NonExistingTextListAdapter.SetText cannot be called");
	}

	public ITextListRowAdapter GetText(string stID)
	{
		return new NonExistingTextListRow(stID);
	}
}
