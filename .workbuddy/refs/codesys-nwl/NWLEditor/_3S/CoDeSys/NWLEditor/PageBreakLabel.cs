namespace _3S.CoDeSys.NWLEditor;

public class PageBreakLabel
{
	public int _iPosition;

	public string _stLabel;

	public bool _bLeftToRight;

	public PageBreakLabel(string stLabel, int iPosition, bool bLeftToRight = false)
	{
		_iPosition = iPosition;
		_stLabel = stLabel;
		_bLeftToRight = bLeftToRight;
	}
}
