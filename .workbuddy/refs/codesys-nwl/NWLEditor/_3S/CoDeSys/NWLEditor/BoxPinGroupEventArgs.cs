using System;

namespace _3S.CoDeSys.NWLEditor;

public class BoxPinGroupEventArgs : EventArgs
{
	private long _lIdBox;

	private string _stGroupName;

	private GroupState _newState;

	public long BoxId => _lIdBox;

	public string Name => _stGroupName;

	public GroupState State => _newState;

	public BoxPinGroupEventArgs(long lIdBox, string stGroupName, GroupState newState)
	{
		_lIdBox = lIdBox;
		_stGroupName = stGroupName;
		_newState = newState;
	}
}
