using System;
using System.Collections.Generic;
using System.Drawing;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

internal class GfxCellBoundsList
{
	private class Item
	{
		public readonly GfxCell Cell;

		public readonly int Level;

		public readonly Point MidPoint;

		public readonly Rectangle Rect;

		public Item(GfxCell cell, Rectangle rect)
		{
			Cell = cell;
			Rect = rect;
			MidPoint = new Point((Rect.Left + Rect.Right) / 2, (Rect.Top + Rect.Bottom) / 2);
			Level = 0;
			while (cell.Parent != null)
			{
				Level++;
				cell = cell.Parent;
			}
		}
	}

	private class ItemComparerForBottomTraversal : IComparer<Item>
	{
		public int Compare(Item a, Item b)
		{
			if (a.MidPoint.X != b.MidPoint.X)
			{
				return a.MidPoint.X - b.MidPoint.X;
			}
			if (a.Rect.Top != b.Rect.Top)
			{
				return a.Rect.Top - b.Rect.Top;
			}
			return a.Level - b.Level;
		}
	}

	private class ItemComparerForLeftTraversal : IComparer<Item>
	{
		public int Compare(Item a, Item b)
		{
			if (a.MidPoint.Y != b.MidPoint.Y)
			{
				return a.MidPoint.Y - b.MidPoint.Y;
			}
			if (b.Rect.Right != a.Rect.Right)
			{
				return b.Rect.Right - a.Rect.Right;
			}
			return a.Level - b.Level;
		}
	}

	private class ItemComparerForRightTraversal : IComparer<Item>
	{
		public int Compare(Item a, Item b)
		{
			if (a.MidPoint.Y != b.MidPoint.Y)
			{
				return a.MidPoint.Y - b.MidPoint.Y;
			}
			if (a.Rect.Left != b.Rect.Left)
			{
				return a.Rect.Left - b.Rect.Left;
			}
			return a.Level - b.Level;
		}
	}

	private class ItemComparerForTopTraversal : IComparer<Item>
	{
		public int Compare(Item a, Item b)
		{
			if (a.MidPoint.X != b.MidPoint.X)
			{
				return a.MidPoint.X - b.MidPoint.X;
			}
			if (b.Rect.Bottom != a.Rect.Bottom)
			{
				return b.Rect.Bottom - a.Rect.Bottom;
			}
			return a.Level - b.Level;
		}
	}

	private LList<Item> _rectSet = new LList<Item>();

	public void Add(GfxCell cell)
	{
		if (cell == null)
		{
			throw new ArgumentNullException("cell");
		}
		_rectSet.Add(new Item(cell, cell.AbsoluteBounds));
	}

	public void Clear()
	{
		_rectSet.Clear();
	}

	public GfxCell FindBottom(GfxCell cell)
	{
		if (cell == null)
		{
			return FindTopMostCell();
		}
		_rectSet.Sort(new ItemComparerForBottomTraversal());
		Rectangle absoluteBounds = cell.AbsoluteBounds;
		int num = int.MinValue;
		int num2 = int.MaxValue;
		GfxCell result = null;
		foreach (Item item in _rectSet)
		{
			int num3 = item.Rect.Top - absoluteBounds.Bottom;
			if (num3 >= 0)
			{
				int overlap = GetOverlap(absoluteBounds.Left, absoluteBounds.Right, item.Rect.Left, item.Rect.Right);
				if (overlap > num || (num == overlap && num3 < num2))
				{
					num = overlap;
					num2 = num3;
					result = item.Cell;
				}
			}
		}
		return result;
	}

	public GfxCell FindBottomMostCell()
	{
		GfxCell gfxCell = null;
		foreach (Item item in _rectSet)
		{
			if (gfxCell == null || item.Rect.Bottom > gfxCell.Bottom)
			{
				gfxCell = item.Cell;
			}
		}
		return gfxCell;
	}

	public GfxCell FindLeft(GfxCell cell)
	{
		if (cell == null)
		{
			return FindRightMostCell();
		}
		_rectSet.Sort(new ItemComparerForLeftTraversal());
		Rectangle absoluteBounds = cell.AbsoluteBounds;
		int num = int.MinValue;
		int num2 = int.MaxValue;
		GfxCell result = null;
		foreach (Item item in _rectSet)
		{
			int num3 = absoluteBounds.Left - item.Rect.Right;
			if (num3 >= 0)
			{
				int overlap = GetOverlap(absoluteBounds.Top, absoluteBounds.Bottom, item.Rect.Top, item.Rect.Bottom);
				if (overlap > num || (num == overlap && num3 < num2))
				{
					num = overlap;
					num2 = num3;
					result = item.Cell;
				}
			}
		}
		return result;
	}

	public GfxCell FindLeftMostCell()
	{
		GfxCell gfxCell = null;
		foreach (Item item in _rectSet)
		{
			if (gfxCell == null || item.Rect.Left < gfxCell.Left)
			{
				gfxCell = item.Cell;
			}
		}
		return gfxCell;
	}

	public GfxCell FindRight(GfxCell cell)
	{
		if (cell == null)
		{
			return FindLeftMostCell();
		}
		_rectSet.Sort(new ItemComparerForRightTraversal());
		Rectangle absoluteBounds = cell.AbsoluteBounds;
		int num = int.MinValue;
		int num2 = int.MaxValue;
		GfxCell result = null;
		foreach (Item item in _rectSet)
		{
			int num3 = item.Rect.Left - absoluteBounds.Right;
			if (num3 >= 0)
			{
				int overlap = GetOverlap(absoluteBounds.Top, absoluteBounds.Bottom, item.Rect.Top, item.Rect.Bottom);
				if (overlap > num || (num == overlap && num3 < num2))
				{
					num = overlap;
					num2 = num3;
					result = item.Cell;
				}
			}
		}
		return result;
	}

	public GfxCell FindRightMostCell()
	{
		GfxCell gfxCell = null;
		foreach (Item item in _rectSet)
		{
			if (gfxCell == null || item.Rect.Right > gfxCell.Right)
			{
				gfxCell = item.Cell;
			}
		}
		return gfxCell;
	}

	public GfxCell FindTop(GfxCell cell)
	{
		if (cell == null)
		{
			return FindBottomMostCell();
		}
		_rectSet.Sort(new ItemComparerForTopTraversal());
		Rectangle absoluteBounds = cell.AbsoluteBounds;
		int num = int.MinValue;
		int num2 = int.MaxValue;
		GfxCell result = null;
		foreach (Item item in _rectSet)
		{
			int num3 = absoluteBounds.Top - item.Rect.Bottom;
			if (num3 >= 0)
			{
				int overlap = GetOverlap(absoluteBounds.Left, absoluteBounds.Right, item.Rect.Left, item.Rect.Right);
				if (overlap > num || (num == overlap && num3 < num2))
				{
					num = overlap;
					num2 = num3;
					result = item.Cell;
				}
			}
		}
		return result;
	}

	public GfxCell FindTopMostCell()
	{
		GfxCell gfxCell = null;
		foreach (Item item in _rectSet)
		{
			if (gfxCell == null || item.Rect.Top < gfxCell.Top)
			{
				gfxCell = item.Cell;
			}
		}
		return gfxCell;
	}

	private static int GetOverlap(int la, int ra, int lb, int rb)
	{
		if (la <= lb)
		{
			la = lb;
		}
		if (ra >= rb)
		{
			ra = rb;
		}
		int num = ra - la;
		if (num > 0)
		{
			return 0;
		}
		return num;
	}
}
