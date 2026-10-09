namespace Inovance.InoPro.InoControls;

public class ContentInsertedEventArgs : LineChangeCommittedEventArgs
{
	private int _nLineCount;

	public int LineCount => _nLineCount;

	public ContentInsertedEventArgs(int nLine, int nLineCount)
		: base(nLine)
	{
		_nLineCount = nLineCount;
	}
}
