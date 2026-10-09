using System.Drawing;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.NWLEditor;

internal class SubNetworkInfo
{
	public int _iStart;

	public int _iEnd;

	public int _iInBranchConnectionCell = -1;

	public int _yInLevel;

	public int _yOutLevel = -1;

	public int _iIn;

	public int _iOut;

	public long _lInId;

	public long _lOutId;

	private Alignments _alignments = new Alignments();

	public Rectangle _margins = Rectangle.Empty;

	private IFormation _formation;

	private GfxCell _cellToInBranch;

	private GfxCell _cellToOutBranch;

	public Alignments Alignments => _alignments;

	public IFormation Formation
	{
		get
		{
			return _formation;
		}
		set
		{
			_formation = value;
		}
	}

	public GfxCell CellConnectedToInBranch
	{
		get
		{
			return _cellToInBranch;
		}
		set
		{
			_cellToInBranch = value;
		}
	}

	public GfxCell CellConnectedToOutBranch
	{
		get
		{
			return _cellToOutBranch;
		}
		set
		{
			_cellToOutBranch = value;
		}
	}

	public bool InputIsBoolean { get; set; }

	public bool OutputIsBoolean { get; set; }

	public int SubnetworkIndex { get; set; }
}
