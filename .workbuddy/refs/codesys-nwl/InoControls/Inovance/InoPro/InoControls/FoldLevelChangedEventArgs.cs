using System;

namespace Inovance.InoPro.InoControls;

public class FoldLevelChangedEventArgs : EventArgs
{
	private int _nEndLine;

	private int _nStartLine;

	public int EndLine => _nEndLine;

	public int StartLine => _nStartLine;

	public FoldLevelChangedEventArgs(int nStartLine, int nEndLine)
	{
		_nStartLine = nStartLine;
		_nEndLine = nEndLine;
	}
}
