using System;
using System.Collections.Generic;
using System.Drawing;
using System.Runtime.CompilerServices;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCProxyCell : GfxCell, ICFCProxyCell, IGfxCell
{
	private CFCCell _cell;

	public CFCCell Cell => _cell;

	ICFCCell ICFCProxyCell.Cell => (ICFCCell)(object)_cell;

	public override Rectangle DisplayRectangle => new Rectangle(Point.Empty, base.Size);

	public override Size PreferredSize => base.Size;

	public override bool UserCanMove => false;

	public override bool UserCanResize => false;

	public override bool UserCanSelect => false;

	IEnumerable<IGfxCell> IGfxCell.Cells
	{
		get
		{
			if (Cells == null)
			{
				yield break;
			}
			foreach (GfxCell cell in Cells)
			{
				if (cell is IGfxCell)
				{
					yield return (IGfxCell)cell;
				}
			}
		}
	}

	IGfxCell IGfxCell.Parent
	{
		get
		{
			GfxCell parent = base.Parent;
			return (IGfxCell)(object)((parent is IGfxCell) ? parent : null);
		}
	}

	public CFCProxyCell(CFCCell cell)
	{
		if (cell == null)
		{
			throw new ArgumentNullException("cell");
		}
		_cell = cell;
	}

	IGfxCell IGfxCell.GetChildAt(Point point)
	{
		GfxCell childAt = GetChildAt(point);
		return (IGfxCell)(object)((childAt is IGfxCell) ? childAt : null);
	}

	bool IGfxCell.Contains(IGfxCell cell, bool recursive)
	{
		if (cell is GfxCell)
		{
			return Contains((GfxCell)(object)cell, recursive);
		}
		return false;
	}

	[SpecialName]
	Rectangle IGfxCell.get_Bounds()
	{
		return base.Bounds;
	}

	[SpecialName]
	string IGfxCell.get_Text()
	{
		return base.Text;
	}

	[SpecialName]
	bool IGfxCell.get_Enabled()
	{
		return base.Enabled;
	}

	[SpecialName]
	bool IGfxCell.get_Visible()
	{
		return base.Visible;
	}

	void IGfxCell.Focus()
	{
		Focus();
	}
}
