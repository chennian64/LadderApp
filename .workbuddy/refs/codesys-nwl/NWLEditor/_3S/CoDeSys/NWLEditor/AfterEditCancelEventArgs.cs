using System.ComponentModel;

namespace _3S.CoDeSys.NWLEditor;

public class AfterEditCancelEventArgs : CancelEventArgs
{
	private string _stPendingText;

	public string PendingText => _stPendingText;

	public AfterEditCancelEventArgs(string stPendingText)
	{
		_stPendingText = stPendingText;
	}
}
