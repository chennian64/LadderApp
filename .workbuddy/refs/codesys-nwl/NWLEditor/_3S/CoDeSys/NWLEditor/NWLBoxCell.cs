#define DEBUG
using System;
using System.Diagnostics;
using System.Drawing;
using System.Linq;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.ToolBox;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLBoxCell : AbstractNWLBasicCell, IHasOnlineValue, INWLDragCell, INWLDropCell
{
	private Rectangle _rDropLabel;

	private bool _bExtensible;

	private bool _bCanUpdate;

	private Image _image;

	private Rectangle _rPlusBounds = Rectangle.Empty;

	private Rectangle _rImageLocation;

	private INWLOnlineValue _online;

	private static readonly int SHADOW_WIDTH = 0;

	private static readonly int ARROW_WIDTH = 9;

	private LList<NWLBoxConnectorCell> _inputConnectors;

	private LList<NWLBoxConnectorCell> _outputConnectors;

	public override Rectangle DisplayRectangle => new Rectangle(0, 0, base.Width + SHADOW_WIDTH, base.Height + SHADOW_WIDTH);

	public bool Extensible
	{
		get
		{
			return _bExtensible;
		}
		set
		{
			_bExtensible = value;
		}
	}

	public bool CanUpdate
	{
		get
		{
			return _bCanUpdate;
		}
		set
		{
			_bCanUpdate = value;
		}
	}

	public Image Image
	{
		get
		{
			return _image;
		}
		set
		{
			_image = value;
		}
	}

	public Rectangle ImageLocation
	{
		get
		{
			return _rImageLocation;
		}
		set
		{
			_rImageLocation = value;
		}
	}

	public Pos HiddenInsertion
	{
		get
		{
			return Pos.None;
		}
		set
		{
		}
	}

	public INWLOnlineValue Online
	{
		get
		{
			return _online;
		}
		set
		{
			_online = value;
		}
	}

	public NWLBoxConnectorCell[] InputConnectors => _inputConnectors.ToArray();

	public NWLBoxConnectorCell[] OutputConnectors => _outputConnectors.ToArray();

	public bool AllowParallelBranch { get; set; }

	public NWLBoxCell(long lItemId)
		: base(lItemId)
	{
		_inputConnectors = new LList<NWLBoxConnectorCell>();
		_outputConnectors = new LList<NWLBoxConnectorCell>();
	}

	protected override void OnPaintAboveCellLayer(PaintEventArgs e)
	{
		base.OnPaintAboveCellLayer(e);
		if (_image != null)
		{
			Rectangle rect = new Rectangle(base.AbsoluteLocation.X + _rImageLocation.X, base.AbsoluteLocation.Y + _rImageLocation.Y, _rImageLocation.Width, _rImageLocation.Height);
			e.Graphics.DrawImage(_image, rect);
		}
		if (base.Changed)
		{
			Pen thickPen = PaintObjects.GetThickPen(NWLOptions.Changed);
			e.Graphics.DrawRectangle(thickPen, base.AbsoluteBounds);
		}
		else if (base.Inserted)
		{
			Pen thickPen2 = PaintObjects.GetThickPen(NWLOptions.Inserted);
			e.Graphics.DrawRectangle(thickPen2, base.AbsoluteBounds);
		}
		NWLNetworkCell nWLNetworkCell = base.TopLevelParent as NWLNetworkCell;
		Debug.Assert(nWLNetworkCell != null);
		if (nWLNetworkCell.DropObject != null)
		{
			PaintDropPositions(e, nWLNetworkCell.DropObject, nWLNetworkCell.DropPoint);
		}
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		Color color = (base.Selected ? Color.FromArgb(247, 226, 234) : base.BackColor);
		Color color2 = ControlPaint.Dark(color);
		using (Brush brush = new SolidBrush(color))
		{
			float width = (base.Selected ? 4f : 1f);
			using Pen pen = new Pen(color2, width);
			e.Graphics.FillRectangle(brush, base.AbsoluteBounds);
			e.Graphics.DrawRectangle(pen, base.AbsoluteBounds);
		}
		if (base.Focused)
		{
			Rectangle absoluteBounds = base.AbsoluteBounds;
			if (base.Selected)
			{
				absoluteBounds.Inflate(-3, -3);
			}
			else
			{
				absoluteBounds.Inflate(-2, -2);
			}
			ControlPaint.DrawFocusRectangle(e.Graphics, absoluteBounds, color2, color);
		}
		color = Color.Transparent;
		if (_bAdded)
		{
			color = base.Adapter.ColorAdded;
		}
		else if (_bDeleted)
		{
			color = base.Adapter.ColorDeleted;
		}
		else if (_bChanged)
		{
			color = base.Adapter.ColorChanged;
		}
		else if (_bAccepted)
		{
			color = Color.Gold;
		}
		if (color != Color.Transparent)
		{
			Rectangle absoluteBounds2 = base.AbsoluteBounds;
			absoluteBounds2.Inflate(1, 1);
			Pen thickPen = PaintObjects.GetThickPen(color);
			e.Graphics.DrawRectangle(thickPen, absoluteBounds2);
		}
		DrawExtensibleInputParenthesis(e.Graphics);
	}

	private void DrawExtensibleInputParenthesis(Graphics graphics)
	{
		int num = base.Cells.Count((GfxCell p) => p is NWLUnselectableTextCell && (p as NWLUnselectableTextCell).Extensible);
		if (num <= 0)
		{
			return;
		}
		int num2 = -1;
		int num3 = -1;
		int num4 = -1;
		foreach (GfxCell item in base.Cells.Where((GfxCell p) => p is NWLUnselectableTextCell && (p as NWLUnselectableTextCell).Extensible))
		{
			int num5 = (item.AbsoluteBounds.Top + item.AbsoluteBounds.Bottom) / 2;
			if (num2 == -1)
			{
				num2 = num5;
			}
			if (num3 < num5)
			{
				num3 = num5;
			}
			if (item.AbsoluteBounds.Bottom > num2)
			{
				num4 = Math.Max(num4, item.AbsoluteBounds.Width);
			}
		}
		int num6 = base.AbsoluteBounds.Left + num4;
		int xRight = num6;
		_rPlusBounds = Common.DrawParenthesis(graphics, num, num2, num3, num6, xRight);
	}

	protected override void OnClick(EventArgs e)
	{
		base.OnClick(e);
		Point pointControl = base.Control.PointToClient(System.Windows.Forms.Control.MousePosition);
		Point pt = base.Control.PointToCanvas(pointControl);
		if (_rPlusBounds.Contains(pt))
		{
			Common.ExecuteInsertInputCommand();
		}
	}

	public Pos GetDropPosition(object objectToDrop, Point p)
	{
		if (objectToDrop == null)
		{
			return Pos.None;
		}
		if (AcceptDropAt(objectToDrop, Pos.Inside) && Contains(Pos.Inside, p, out var r))
		{
			return Pos.Inside;
		}
		if (AcceptDropAt(objectToDrop, Pos.Up) && Contains(Pos.Up, p, out r))
		{
			return Pos.Up;
		}
		if (AcceptDropAt(objectToDrop, Pos.Down) && Contains(Pos.Down, p, out r))
		{
			return Pos.Down;
		}
		return Pos.None;
	}

	public bool AcceptDropAt(object o, Pos pos)
	{
		//IL_0137: Unknown result type (might be due to invalid IL or missing references)
		//IL_013e: Invalid comparison between Unknown and I4
		if (o != null)
		{
			NWLEditor nWLEditor = null;
			if (base.Control.Parent is NWLEditor)
			{
				nWLEditor = base.Control.Parent as NWLEditor;
			}
			if (o is IToolBoxItem)
			{
				if (!(o is NWLToolBoxItem nWLToolBoxItem))
				{
					return false;
				}
				if (pos == Pos.Inside && _bExtensible && nWLToolBoxItem == NWLToolBoxItem.Input)
				{
					return true;
				}
				if (pos == Pos.Inside && nWLToolBoxItem.IsBox && nWLToolBoxItem != NWLToolBoxItem.ConversionBox)
				{
					return true;
				}
				if ((pos & (Pos.Up | Pos.Down)) > Pos.None && (nWLToolBoxItem == NWLToolBoxItem.ContactParallel || nWLToolBoxItem == NWLToolBoxItem.ContactParallelNegated) && AllowParallelBranch)
				{
					return true;
				}
			}
			else
			{
				if (nWLEditor != null && o is IBoxTree && nWLEditor.DraggedCell is NWLBoxConnectorCell)
				{
					return false;
				}
				IType type;
				if (o is IBoxTreeBox4)
				{
					IBoxTreeBox4 val = (IBoxTreeBox4)((o is IBoxTreeBox4) ? o : null);
					if (base.Tag is long)
					{
						PositionHelper.SplitPosition((long)base.Tag, out var nPositionId, out var _);
						if (NWLElementPosition.GetItemId(nPositionId) == ((INWLItem)val).Id)
						{
							return false;
						}
					}
					if (pos == Pos.Inside && val.Ordinary)
					{
						return true;
					}
				}
				else if (o is string && pos == Pos.Inside && !string.IsNullOrEmpty(Common.GetVariableToDeclare(nWLEditor?.ObjectGuid ?? Guid.Empty, o as string, out type)) && type != null && (int)type.Class == 28)
				{
					return true;
				}
			}
		}
		return false;
	}

	public void PaintDropPositions(PaintEventArgs e, object dropObj, Point dropPoint)
	{
		_ = base.AbsoluteBounds.Height / 2;
		int aRROW_WIDTH = ARROW_WIDTH;
		aRROW_WIDTH /= 2;
		Rectangle r;
		if (AcceptDropAt(dropObj, Pos.Inside))
		{
			string text = ((dropObj != NWLToolBoxItem.Input) ? Strings.Replace : Strings.AppendInput);
			SizeF sizeF = e.Graphics.MeasureString(text, base.Font);
			_rDropLabel = new Rectangle((base.AbsoluteBounds.Left + base.AbsoluteBounds.Right - (int)sizeF.Width) / 2, (base.AbsoluteBounds.Bottom + base.AbsoluteBounds.Top - (int)sizeF.Height) / 2, (int)sizeF.Width, (int)sizeF.Height);
			int num = 1;
			bool num2 = Contains(Pos.Inside, dropPoint, out r);
			Brush brush = Brushes.LightGray;
			_rDropLabel.Inflate(1, 1);
			if (num2)
			{
				_rDropLabel.Inflate(1, 1);
				num++;
				brush = Brushes.LightGreen;
			}
			e.Graphics.FillRectangle(brush, _rDropLabel);
			e.Graphics.DrawString(text, base.Font, Brushes.Black, _rDropLabel.Left + num, _rDropLabel.Top + num);
			e.Graphics.DrawRectangle(Pens.Black, _rDropLabel);
		}
		if (AcceptDropAt(dropObj, Pos.Up))
		{
			bool num3 = Contains(Pos.Up, dropPoint, out r);
			if (num3)
			{
				aRROW_WIDTH++;
			}
			Point[] array = new Point[3];
			array[0].X = r.Left;
			if (num3)
			{
				array[0].X--;
			}
			array[0].Y = r.Bottom;
			array[1].X = array[0].X + aRROW_WIDTH;
			array[1].Y = array[0].Y - 2 * aRROW_WIDTH;
			array[2].X = array[1].X + aRROW_WIDTH;
			array[2].Y = array[0].Y;
			Brush brush = Brushes.LightGray;
			if (num3)
			{
				brush = Brushes.LightGreen;
				aRROW_WIDTH--;
			}
			if (Options.Singleton.ShowBoxIcon && ImageLocation.IntersectsWith(r))
			{
				r.Inflate(1, 1);
				e.Graphics.FillRectangle(Brushes.White, r);
			}
			e.Graphics.FillPolygon(brush, array);
			e.Graphics.DrawPolygon(Pens.Black, array);
		}
		if (AcceptDropAt(dropObj, Pos.Down))
		{
			bool num4 = Contains(Pos.Down, dropPoint, out r);
			if (num4)
			{
				aRROW_WIDTH++;
			}
			Point[] array = new Point[3];
			array[0].X = r.Left;
			if (num4)
			{
				array[0].X--;
			}
			array[0].Y = r.Top;
			array[1].X = array[0].X + aRROW_WIDTH;
			array[1].Y = array[0].Y + 2 * aRROW_WIDTH;
			array[2].X = array[1].X + aRROW_WIDTH;
			array[2].Y = array[0].Y;
			Brush brush = Brushes.LightGray;
			if (num4)
			{
				brush = Brushes.LightGreen;
				aRROW_WIDTH--;
			}
			if (Options.Singleton.ShowBoxIcon && ImageLocation.IntersectsWith(r))
			{
				r.Inflate(1, 1);
				e.Graphics.FillRectangle(Brushes.White, r);
			}
			e.Graphics.FillPolygon(brush, array);
			e.Graphics.DrawPolygon(Pens.Black, array);
		}
	}

	public bool Contains(Pos position, Point p, out Rectangle r)
	{
		_ = base.AbsoluteBounds.Height / 2 / 4;
		switch (position)
		{
		case Pos.Inside:
			r = _rDropLabel;
			return _rDropLabel.Contains(p);
		case Pos.Up:
			r = new Rectangle((base.AbsoluteBounds.Left + base.AbsoluteBounds.Right) / 2, (base.AbsoluteBounds.Bottom + base.AbsoluteBounds.Top) / 2, ARROW_WIDTH, ARROW_WIDTH);
			return r.Contains(p);
		case Pos.Down:
			r = new Rectangle((base.AbsoluteBounds.Left + base.AbsoluteBounds.Right) / 2, (base.AbsoluteBounds.Bottom + base.AbsoluteBounds.Top) / 2 + 12, ARROW_WIDTH, ARROW_WIDTH);
			return r.Contains(p);
		default:
			r = default(Rectangle);
			return false;
		}
	}

	public bool CanBeginDrag(Point p)
	{
		return base.AbsoluteBounds.Contains(p);
	}

	internal void AddConnector(NWLBoxConnectorCell boxConnectorCell)
	{
		if (boxConnectorCell.Input)
		{
			_inputConnectors.Add(boxConnectorCell);
		}
		else
		{
			_outputConnectors.Add(boxConnectorCell);
		}
	}
}
