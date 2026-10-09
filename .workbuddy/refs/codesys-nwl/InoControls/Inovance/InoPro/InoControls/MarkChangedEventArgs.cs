using System;

namespace Inovance.InoPro.InoControls;

public class MarkChangedEventArgs : EventArgs
{
	private int _nOffset;

	private int _nLength;

	public int Offset => _nOffset;

	public int Length => _nLength;

	public MarkChangedEventArgs(int nOffset, int nLength)
	{
		_nOffset = nOffset;
		_nLength = nLength;
	}
}
