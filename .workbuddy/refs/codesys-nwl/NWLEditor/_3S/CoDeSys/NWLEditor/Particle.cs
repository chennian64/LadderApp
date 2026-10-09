using System.Drawing;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.NWLEditor;

internal class Particle : AbstractFormation
{
	private GfxCell _gfxCell;

	public override IFormation[] Elements => null;

	public override Rectangle BoundingBox
	{
		get
		{
			_rBoundingBox = _gfxCell.Bounds;
			return _rBoundingBox;
		}
	}

	public GfxCell Cell
	{
		get
		{
			return _gfxCell;
		}
		set
		{
			_gfxCell = value;
		}
	}

	public Particle(GfxCell gfxCell)
	{
		_gfxCell = gfxCell;
	}

	public override void AddElement(IFormation formation)
	{
	}

	public override void InsertElement(IFormation formation, int index)
	{
	}

	public override void RemoveElement(int index)
	{
	}

	public override void Move(int x, int y)
	{
		_gfxCell.Location = new Point(_gfxCell.Location.X + x, _gfxCell.Location.Y + y);
		_rBoundingBox.Offset(x, y);
	}
}
