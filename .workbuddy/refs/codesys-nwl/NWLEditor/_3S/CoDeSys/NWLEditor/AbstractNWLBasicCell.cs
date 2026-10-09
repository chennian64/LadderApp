using System.Drawing;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.NWLEditor;

internal abstract class AbstractNWLBasicCell : AbstractNWLCell, INeighborCells, IModificationCell
{
	private GfxCell _cellLeftNeighbor;

	private GfxCell _cellRightNeighbor;

	private GfxCell _cellUpperNeighbor;

	private GfxCell _cellLowerNeighbor;

	protected bool _bAdded;

	protected bool _bDeleted;

	protected bool _bChanged;

	protected bool _bAccepted;

	protected bool _bDeletedAfter;

	protected bool _bDeletedBefore;

	protected bool _bInserted;

	public override Size PreferredSize => base.Size;

	public override bool UserCanMove => true;

	public override bool UserCanResize => false;

	public override bool UserCanSelect => true;

	public virtual GfxCell LeftCell
	{
		get
		{
			return _cellLeftNeighbor;
		}
		set
		{
			_cellLeftNeighbor = value;
		}
	}

	public virtual GfxCell RightCell
	{
		get
		{
			return _cellRightNeighbor;
		}
		set
		{
			_cellRightNeighbor = value;
		}
	}

	public virtual GfxCell UpperCell
	{
		get
		{
			return _cellUpperNeighbor;
		}
		set
		{
			_cellUpperNeighbor = value;
		}
	}

	public virtual GfxCell LowerCell
	{
		get
		{
			return _cellLowerNeighbor;
		}
		set
		{
			_cellLowerNeighbor = value;
		}
	}

	public bool Added
	{
		get
		{
			return _bAdded;
		}
		set
		{
			_bAdded = value;
		}
	}

	public bool Deleted
	{
		get
		{
			return _bDeleted;
		}
		set
		{
			_bDeleted = value;
		}
	}

	public bool Changed
	{
		get
		{
			return _bChanged;
		}
		set
		{
			_bChanged = value;
		}
	}

	public bool Accepted
	{
		get
		{
			return _bAccepted;
		}
		set
		{
			_bAccepted = value;
		}
	}

	public bool DeletedAfter
	{
		get
		{
			return _bDeletedAfter;
		}
		set
		{
			_bDeletedAfter = value;
		}
	}

	public bool DeletedBefore
	{
		get
		{
			return _bDeletedBefore;
		}
		set
		{
			_bDeletedBefore = value;
		}
	}

	public bool Inserted
	{
		get
		{
			return _bInserted;
		}
		set
		{
			_bInserted = value;
		}
	}

	public AbstractNWLBasicCell()
	{
	}

	public AbstractNWLBasicCell(long nItemId)
		: base(nItemId)
	{
	}
}
