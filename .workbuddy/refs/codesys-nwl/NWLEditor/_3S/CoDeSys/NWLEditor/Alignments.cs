using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

internal class Alignments
{
	private LList<CellSet> _leftAlignments;

	private LList<CellSet> _rightAlignments;

	public LList<CellSet> Left
	{
		get
		{
			return _leftAlignments;
		}
		set
		{
			_leftAlignments = value;
		}
	}

	public LList<CellSet> Right
	{
		get
		{
			return _rightAlignments;
		}
		set
		{
			_rightAlignments = value;
		}
	}

	public Alignments()
	{
		_leftAlignments = new LList<CellSet>();
		_rightAlignments = new LList<CellSet>();
	}
}
