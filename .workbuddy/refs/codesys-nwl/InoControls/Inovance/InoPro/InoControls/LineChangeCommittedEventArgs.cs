using System;

namespace Inovance.InoPro.InoControls;

public class LineChangeCommittedEventArgs : EventArgs
{
	private int _nLine;

	public int Line => _nLine;

	public LineChangeCommittedEventArgs(int nLine)
	{
		_nLine = nLine;
	}
}
