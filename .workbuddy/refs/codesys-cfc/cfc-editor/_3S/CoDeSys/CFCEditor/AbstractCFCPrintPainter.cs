using System;
using System.Collections;
using System.Drawing;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Printing;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal abstract class AbstractCFCPrintPainter : IPrintPainterEx
{
	private int _nPage;

	private CFCGfxEdPrint _print;

	protected GfxEdAdapter _adapter;

	protected GfxEdControl _control;

	private int _nHorzPages;

	private int _nVertPages;

	private float _nScale;

	protected ICFCRoutingImplementationObject _impl;

	private int _nHorzAlign;

	private int _nVertAlign;

	public int Page => _nPage;

	public float Scale => _nScale;

	public int HorizontalPages => _nHorzPages + 1;

	public int VerticalPages => _nVertPages + 1;

	public AbstractCFCPrintPainter(GfxEdAdapter adapter, float scale)
	{
		//IL_0051: Unknown result type (might be due to invalid IL or missing references)
		//IL_005b: Expected O, but got Unknown
		if (adapter == null)
		{
			throw new ArgumentNullException("adapter");
		}
		_adapter = adapter;
		_control = _adapter.Control;
		_adapter.RefillConnectionColorTable(null, bIncludeColorMapping: true);
		_nScale = scale;
		_impl = (ICFCRoutingImplementationObject)((ICloneable)adapter.Host.RoutingImplementationObject).Clone();
		_adapter.PrintImplementationObject = _impl;
		_adapter.Reload();
	}

	public bool PrintPage(IPrintContext ctx, out int nConsumedHeight)
	{
		if (_print == null)
		{
			_print = new CFCGfxEdPrint(_control);
		}
		_print.GetPageCount(ctx.ThisPageRect, ctx.FullPageRect, out _nHorzPages, out _nVertPages);
		bool num = PrintPage(ctx, _print, out nConsumedHeight);
		_nPage++;
		if (!num && _control != null)
		{
			_control.Dispose();
			_control = null;
			_nVertAlign = 0;
			_nHorzAlign = 0;
		}
		return num;
	}

	protected Rectangle ApplyScaling(Rectangle rectOriginal, float scaleFactor)
	{
		Rectangle result = rectOriginal;
		if (scaleFactor != 1f)
		{
			result.Width = (int)((float)result.Width / scaleFactor);
			result.Height = (int)((float)result.Height / scaleFactor);
		}
		return result;
	}

	protected Point ApplyScaling(Point pointOriginal, float scaleFactor)
	{
		Point result = pointOriginal;
		if (scaleFactor != 1f)
		{
			result.X = (int)((float)result.X / scaleFactor);
			result.Y = (int)((float)result.Y / scaleFactor);
		}
		return result;
	}

	protected bool AdjustToPageHorizontally(int nPos, LDictionary<long, object> alreadyMoved)
	{
		//IL_0045: Unknown result type (might be due to invalid IL or missing references)
		//IL_004c: Expected O, but got Unknown
		//IL_0174: Unknown result type (might be due to invalid IL or missing references)
		//IL_017b: Expected O, but got Unknown
		ICFCItemList items = ((ICFCImplementationObject)_impl).Items;
		int num = 0;
		int num2 = int.MaxValue;
		bool flag = false;
		_nHorzAlign++;
		int gridSize = _adapter.GridSize;
		foreach (ICFCItem item in (IEnumerable)items)
		{
			ICFCItem val = item;
			if (!alreadyMoved.ContainsKey(val.Id))
			{
				GfxCell cellForItem = _adapter.GetCellForItem(val.Id);
				if (cellForItem != null && val is ICFCElement && cellForItem.Bounds.Left - gridSize < nPos && cellForItem.Bounds.Right + gridSize > nPos && (!(cellForItem is CFCCommentElementCell) || cellForItem.Bounds.Width <= nPos / 3))
				{
					_ = cellForItem.Bounds.Left;
					num = Math.Max(num, nPos - cellForItem.Bounds.Left + gridSize);
					num2 = Math.Min(num2, cellForItem.Bounds.Left - gridSize);
					flag = true;
					alreadyMoved[val.Id] = null;
				}
			}
		}
		if (flag)
		{
			num /= _adapter.GridSize;
			foreach (ICFCItem item2 in (IEnumerable)items)
			{
				ICFCItem val2 = item2;
				GfxCell cellForItem2 = _adapter.GetCellForItem(val2.Id);
				if (cellForItem2 != null && val2 is ICFCElement && cellForItem2.Bounds.Left >= num2)
				{
					cellForItem2.Bounds = _adapter.GridToPixel(new Rectangle(cellForItem2.Bounds.Left / _adapter.GridSize + num + 2, cellForItem2.Bounds.Top / _adapter.GridSize, cellForItem2.Bounds.Width / _adapter.GridSize, cellForItem2.Bounds.Height / _adapter.GridSize));
				}
			}
		}
		if (_nHorzAlign >= HorizontalPages)
		{
			return !flag;
		}
		return false;
	}

	protected bool AdjustToPageVertically(int nPos, LDictionary<long, object> alreadyMoved)
	{
		//IL_0038: Unknown result type (might be due to invalid IL or missing references)
		//IL_003f: Expected O, but got Unknown
		//IL_0123: Unknown result type (might be due to invalid IL or missing references)
		//IL_012a: Expected O, but got Unknown
		ICFCItemList items = ((ICFCImplementationObject)_impl).Items;
		int num = 0;
		int num2 = int.MaxValue;
		bool flag = false;
		_nVertAlign++;
		foreach (ICFCItem item in (IEnumerable)items)
		{
			ICFCItem val = item;
			if (!alreadyMoved.ContainsKey(val.Id))
			{
				GfxCell cellForItem = _adapter.GetCellForItem(val.Id);
				if (cellForItem != null && val is ICFCElement && cellForItem.Bounds.Top < nPos && cellForItem.Bounds.Bottom > nPos)
				{
					num = Math.Max(num, nPos - cellForItem.Bounds.Top);
					num2 = Math.Min(num2, cellForItem.Bounds.Top);
					flag = true;
					alreadyMoved[val.Id] = null;
				}
			}
		}
		if (flag)
		{
			num /= _adapter.GridSize;
			foreach (ICFCItem item2 in (IEnumerable)items)
			{
				ICFCItem val2 = item2;
				GfxCell cellForItem2 = _adapter.GetCellForItem(val2.Id);
				if (cellForItem2 != null && val2 is ICFCElement && cellForItem2.Bounds.Top >= num2)
				{
					cellForItem2.Bounds = _adapter.GridToPixel(new Rectangle(cellForItem2.Bounds.Left / _adapter.GridSize, cellForItem2.Bounds.Top / _adapter.GridSize + num + 2, cellForItem2.Bounds.Width / _adapter.GridSize, cellForItem2.Bounds.Height / _adapter.GridSize));
				}
			}
		}
		if (_nVertAlign >= VerticalPages)
		{
			return !flag;
		}
		return false;
	}

	protected abstract bool PrintPage(IPrintContext ctx, CFCGfxEdPrint print, out int nConsumedHeight);

	protected void RefreshPageCount(Rectangle firstPageRect, Rectangle subsequentPageRect)
	{
		if (_print != null)
		{
			_print.GetPageCount(firstPageRect, subsequentPageRect, out _nHorzPages, out _nVertPages);
		}
	}
}
