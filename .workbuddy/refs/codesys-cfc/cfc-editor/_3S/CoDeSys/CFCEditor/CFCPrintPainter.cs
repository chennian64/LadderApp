using System.Collections.Generic;
using System.Drawing;
using System.Linq;
using System.Windows.Forms;
using _3S.CoDeSys.Core.Printing;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCPrintPainter : AbstractCFCPrintPainter
{
	private class ConnectionLineMark
	{
		private Point _pt;

		private int _mark;

		private long _connectionId;

		private int _nHorizontalPage;

		private int _nVerticalPage;

		private Orientation _orientation;

		public Point Point => _pt;

		public int Mark
		{
			get
			{
				return _mark;
			}
			set
			{
				_mark = value;
			}
		}

		public int HorizontalPage
		{
			get
			{
				return _nHorizontalPage;
			}
			set
			{
				_nHorizontalPage = value;
			}
		}

		public int VerticalPage
		{
			get
			{
				return _nVerticalPage;
			}
			set
			{
				_nVerticalPage = value;
			}
		}

		public long ConnectionId => _connectionId;

		public Orientation Orientation => _orientation;

		public ConnectionLineMark(Point point, int mark, long id, int nHorizontalPage, int nVerticalPage, Orientation orientation)
		{
			_pt = point;
			_mark = mark;
			_connectionId = id;
			_nHorizontalPage = nHorizontalPage;
			_nVerticalPage = nVerticalPage;
			_orientation = orientation;
		}
	}

	private int _nReference = 1;

	private LList<ConnectionLineMark> _referencePoints = new LList<ConnectionLineMark>();

	public CFCPrintPainter(GfxEdAdapter adapter, float scale)
		: base(adapter, scale)
	{
	}

	protected override bool PrintPage(IPrintContext ctx, CFCGfxEdPrint print, out int nConsumedHeight)
	{
		if (ctx.ThisPageRect.Height < ctx.FullPageRect.Height)
		{
			nConsumedHeight = ctx.ThisPageRect.Height;
			return true;
		}
		if (base.Page == 1)
		{
			Rectangle subsequentPageRect = ApplyScaling(ctx.FullPageRect, base.Scale);
			Rectangle firstPageRect = ApplyScaling(ctx.ThisPageRect, base.Scale);
			RefreshPageCount(firstPageRect, subsequentPageRect);
			LDictionary<long, object> alreadyMoved = new LDictionary<long, object>();
			LDictionary<long, object> alreadyMoved2 = new LDictionary<long, object>();
			for (int i = subsequentPageRect.Width; !AdjustToPageHorizontally(i, alreadyMoved); i += subsequentPageRect.Width)
			{
			}
			for (int j = firstPageRect.Height; !AdjustToPageVertically(j, alreadyMoved2); j += subsequentPageRect.Height)
			{
			}
			_impl.RoutingPaths.ClearControlpoints();
			_impl.RoutingPaths.Clear();
			_adapter.Validate();
			if (base.Scale != 1f)
			{
				_control.ZoomFactor = base.Scale;
			}
			DrawConnectionMarks(ctx);
		}
		return print.PrintPage(ctx.Graphics, ctx.ThisPageRect, base.Scale, out nConsumedHeight);
	}

	private void DrawConnectionMarks(IPrintContext ctx)
	{
		int gridSize = _adapter.GridSize;
		Rectangle rectangle = ApplyScaling(ctx.FullPageRect, base.Scale);
		Rectangle rectangle2 = ApplyScaling(ctx.ThisPageRect, base.Scale);
		for (int i = 0; i < base.VerticalPages; i++)
		{
			int y = i switch
			{
				0 => 0, 
				1 => rectangle2.Height, 
				_ => rectangle2.Height + (i - 1) * rectangle.Height, 
			};
			Rectangle rectangle3 = _adapter.PixelToGrid(new Rectangle(0, y, rectangle2.Width, rectangle2.Height));
			for (int j = 0; j < base.HorizontalPages; j++)
			{
				int num = ((i > 0) ? (i * rectangle3.Height) : 0);
				int num2 = ((j > 0) ? (j * rectangle3.Width) : 0);
				for (int k = num; k < rectangle3.Height + i * rectangle3.Height; k++)
				{
					Point point = new Point(rectangle3.Right, k);
					Point point2 = _adapter.GridToPixel(point);
					IEnumerable<long> connectionIds = _adapter.RoutingTable.GetConnectionIds(point.X, point.Y);
					if (connectionIds.Count() == 0)
					{
						connectionIds = _adapter.RoutingTable.GetConnectionIds(point.X - 1, point.Y);
					}
					if (connectionIds.Count() > 0)
					{
						ConnectionLineMark clm2 = new ConnectionLineMark(point2, _nReference, connectionIds.Sum((long p) => p), j + 1, i, Orientation.Horizontal);
						ConnectionLineMark connectionLineMark = _referencePoints.FirstOrDefault((ConnectionLineMark p) => p.ConnectionId == clm2.ConnectionId);
						if (connectionLineMark != null)
						{
							clm2.Mark = connectionLineMark.Mark;
						}
						else
						{
							_nReference++;
						}
						if (!_referencePoints.Any((ConnectionLineMark p) => p.Point.X == clm2.Point.X && p.ConnectionId == clm2.ConnectionId && p.HorizontalPage == clm2.HorizontalPage && p.VerticalPage == clm2.VerticalPage))
						{
							_referencePoints.Add(clm2);
						}
					}
				}
				if (i > 0)
				{
					for (int l = num2; l < rectangle3.Width + j * rectangle3.Width; l++)
					{
						Point point3 = new Point(l, rectangle3.Top);
						Point point4 = _adapter.GridToPixel(point3);
						IEnumerable<long> connectionIds2 = _adapter.RoutingTable.GetConnectionIds(point3.X, point3.Y);
						if (connectionIds2.Count() > 0)
						{
							ConnectionLineMark clm = new ConnectionLineMark(point4, _nReference, connectionIds2.Sum((long p) => p), j + 1, i, Orientation.Vertical);
							ConnectionLineMark connectionLineMark2 = _referencePoints.FirstOrDefault((ConnectionLineMark p) => p.ConnectionId == clm.ConnectionId);
							if (connectionLineMark2 != null)
							{
								clm.Mark = connectionLineMark2.Mark;
							}
							else
							{
								_nReference++;
							}
							if (!_referencePoints.Any((ConnectionLineMark p) => p.Point.Y == clm.Point.Y && p.ConnectionId == clm.ConnectionId && p.HorizontalPage == clm.HorizontalPage && p.VerticalPage == clm.VerticalPage))
							{
								_referencePoints.Add(clm);
							}
						}
					}
				}
				rectangle3 = new Rectangle(rectangle3.Right, rectangle3.Top, rectangle2.Width / gridSize + 1, rectangle2.Height / gridSize);
			}
		}
		foreach (ConnectionLineMark referencePoint in _referencePoints)
		{
			if (referencePoint.Orientation == Orientation.Horizontal)
			{
				Point point5 = referencePoint.Point;
				point5.Offset(new Point(0, -gridSize / 2));
				CFCPrintConnectionMarkCell cFCPrintConnectionMarkCell = new CFCPrintConnectionMarkCell();
				cFCPrintConnectionMarkCell.Text = referencePoint.Mark.ToString();
				cFCPrintConnectionMarkCell.Size = cFCPrintConnectionMarkCell.GetPreferredSize(ctx.Graphics);
				cFCPrintConnectionMarkCell.Location = new Point(referencePoint.HorizontalPage * rectangle2.Width - cFCPrintConnectionMarkCell.Size.Width - 8, point5.Y);
				_control.Cells.Add(cFCPrintConnectionMarkCell);
				point5 = referencePoint.Point;
				point5.Offset(new Point(0, -gridSize / 2));
				CFCPrintConnectionMarkCell cFCPrintConnectionMarkCell2 = new CFCPrintConnectionMarkCell();
				cFCPrintConnectionMarkCell2.Text = referencePoint.Mark.ToString();
				cFCPrintConnectionMarkCell2.Size = cFCPrintConnectionMarkCell2.GetPreferredSize(ctx.Graphics);
				cFCPrintConnectionMarkCell2.Location = new Point(referencePoint.HorizontalPage * rectangle2.Width + 8, point5.Y);
				_control.Cells.Add(cFCPrintConnectionMarkCell2);
			}
			else
			{
				Point point6 = referencePoint.Point;
				int y2 = ((referencePoint.VerticalPage != 1) ? (rectangle2.Height + (referencePoint.VerticalPage - 1) * rectangle.Height) : rectangle2.Height);
				point6.Y = y2;
				point6.Offset(new Point(-gridSize / 2, -gridSize / 3));
				CFCPrintConnectionMarkCell cFCPrintConnectionMarkCell3 = new CFCPrintConnectionMarkCell();
				cFCPrintConnectionMarkCell3.Text = referencePoint.Mark.ToString();
				cFCPrintConnectionMarkCell3.Size = cFCPrintConnectionMarkCell3.GetPreferredSize(ctx.Graphics);
				cFCPrintConnectionMarkCell3.Location = new Point(point6.X, point6.Y - cFCPrintConnectionMarkCell3.Size.Height);
				_control.Cells.Add(cFCPrintConnectionMarkCell3);
				CFCPrintConnectionMarkCell cFCPrintConnectionMarkCell4 = new CFCPrintConnectionMarkCell();
				cFCPrintConnectionMarkCell4.Text = referencePoint.Mark.ToString();
				cFCPrintConnectionMarkCell4.Size = cFCPrintConnectionMarkCell4.GetPreferredSize(ctx.Graphics);
				cFCPrintConnectionMarkCell4.Location = new Point(point6.X, point6.Y + cFCPrintConnectionMarkCell4.Bounds.Height / 2);
				_control.Cells.Add(cFCPrintConnectionMarkCell4);
			}
		}
		_control.Refresh();
	}
}
