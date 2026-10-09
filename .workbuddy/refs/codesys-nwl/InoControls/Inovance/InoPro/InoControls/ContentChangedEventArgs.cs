using System;

namespace Inovance.InoPro.InoControls;

public class ContentChangedEventArgs : EventArgs
{
	private int _nLength;

	private int _nLineCount;

	private int _nOffset;

	private int _nStartLine;

	public int Length => _nLength;

	public int LineCount => _nLineCount;

	public int Offset => _nOffset;

	public int StartLine => _nStartLine;

	public ContentChangedEventArgs(int nStartLine, int nLineCount, int nOffset, int nLength)
	{
		_nStartLine = nStartLine;
		_nLineCount = nLineCount;
		_nOffset = nOffset;
		_nLength = nLength;
	}
}
