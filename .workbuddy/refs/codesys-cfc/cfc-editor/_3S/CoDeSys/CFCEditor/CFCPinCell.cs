#define DEBUG
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Runtime.CompilerServices;
using System.Windows.Forms;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCPinCell : CFCCell, ICFCPinCell, ICFCCell, IGfxCell
{
	private bool _bIsCollisionDetected;

	private readonly Pen COLLISION_PEN = Pens.Red;

	private Pen _pen;

	private static readonly StringFormat s_stringFormat;

	private bool _bPretendsToBeConnected;

	private Image _imgPadLock;

	private Rectangle _rectPadLock = Rectangle.Empty;

	public override Rectangle DisplayRectangle => new Rectangle(Point.Empty, base.Size);

	public override Size PreferredSize => base.Size;

	public override bool UserCanMove => false;

	public override bool UserCanResize => false;

	public override bool UserCanSelect => true;

	public bool IsCollisionDetected
	{
		get
		{
			return _bIsCollisionDetected;
		}
		set
		{
			_bIsCollisionDetected = value;
		}
	}

	public Pen Pen
	{
		get
		{
			return _pen;
		}
		set
		{
			_pen = value;
		}
	}

	public bool PretendsToBeConnected
	{
		get
		{
			return _bPretendsToBeConnected;
		}
		set
		{
			_bPretendsToBeConnected = value;
		}
	}

	internal Rectangle PadLockRectangle => _rectPadLock;

	bool ICFCPinCell.Negated
	{
		get
		{
			ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
			ICFCItem obj2 = ((obj is ICFCPin) ? obj : null);
			Debug.Assert(obj2 != null);
			return ((ICFCPin)obj2).Negated;
		}
	}

	SetReset ICFCPinCell.SetReset
	{
		get
		{
			//IL_0029: Unknown result type (might be due to invalid IL or missing references)
			ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
			ICFCItem obj2 = ((obj is ICFCPin) ? obj : null);
			Debug.Assert(obj2 != null);
			return ((ICFCPin)obj2).SetReset;
		}
	}

	SetResetRef ICFCPinCell.SetResetRef
	{
		get
		{
			//IL_0029: Unknown result type (might be due to invalid IL or missing references)
			ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
			ICFCItem obj2 = ((obj is ICFCPin2) ? obj : null);
			Debug.Assert(obj2 != null);
			return ((ICFCPin2)obj2).SetResetRef;
		}
	}

	static CFCPinCell()
	{
		s_stringFormat = new StringFormat(StringFormat.GenericDefault);
		s_stringFormat.Alignment = StringAlignment.Far;
		s_stringFormat.LineAlignment = StringAlignment.Far;
	}

	public CFCPinCell(GfxEdAdapter adapter, long nItemId)
		: base(adapter, nItemId)
	{
		_imgPadLock = ((IEngine)APEnvironment.Engine).ResourceManager.GetBitmap(GetType(), "_3S.CoDeSys.CFCEditor.Resources.Padlock.png");
	}

	protected override CFCTextCell GetInputAssistantTargetCell()
	{
		return null;
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		//IL_004c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0051: Unknown result type (might be due to invalid IL or missing references)
		//IL_0053: Unknown result type (might be due to invalid IL or missing references)
		//IL_0066: Expected I4, but got Unknown
		//IL_0203: Unknown result type (might be due to invalid IL or missing references)
		//IL_0209: Invalid comparison between Unknown and I4
		//IL_02c1: Unknown result type (might be due to invalid IL or missing references)
		//IL_02c6: Unknown result type (might be due to invalid IL or missing references)
		//IL_02b2: Unknown result type (might be due to invalid IL or missing references)
		//IL_02b7: Unknown result type (might be due to invalid IL or missing references)
		//IL_02bc: Unknown result type (might be due to invalid IL or missing references)
		//IL_02c8: Unknown result type (might be due to invalid IL or missing references)
		//IL_02df: Expected I4, but got Unknown
		base.OnPaintCellLayer(e);
		ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
		ICFCPin val = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
		Debug.Assert(val != null);
		Rectangle absoluteBounds = base.AbsoluteBounds;
		int num = (absoluteBounds.Top + absoluteBounds.Bottom) / 2;
		PinDirection direction = val.Direction;
		int num2;
		int num3;
		switch ((int)direction)
		{
		default:
			num2 = ((!_bPretendsToBeConnected) ? (absoluteBounds.Left + absoluteBounds.Width / 2) : (absoluteBounds.Left + absoluteBounds.Width / 2 + absoluteBounds.Width / 4));
			num3 = absoluteBounds.Right;
			break;
		case 1:
			num2 = absoluteBounds.Left;
			num3 = ((!_bPretendsToBeConnected) ? (absoluteBounds.Left + absoluteBounds.Width / 2) : (absoluteBounds.Left + absoluteBounds.Width / 2 - absoluteBounds.Width / 4));
			break;
		}
		if (base.Selected)
		{
			using (new SolidBrush(base.SelectedDarkBackColor))
			{
				e.Graphics.FillRectangle(Brushes.DarkRed, num2, num - 4, num3 - num2, 8);
			}
		}
		else if (base.Adapter.ForcedValueCache.ContainsKey(base.ItemId))
		{
			using SolidBrush brush2 = new SolidBrush(Color.FromArgb(0, 204, 0));
			e.Graphics.FillRectangle(brush2, num2, num - 4, num3 - num2, 8);
		}
		if (val.Negated)
		{
			int num4 = (num3 - num2) / 2;
			using (Brush brush3 = new SolidBrush(base.Selected ? base.SelectedBackColor : base.BackColor))
			{
				e.Graphics.FillEllipse(brush3, num2, num - num4, 2 * num4, 2 * num4);
			}
			e.Graphics.DrawEllipse(Common.PEN_DEFAULT, num2, num - num4, 2 * num4, 2 * num4);
		}
		else
		{
			e.Graphics.DrawLine(_pen, num2, num, num3, num);
			if ((int)val.Direction == 2)
			{
				e.Graphics.DrawLine(_pen, num2 - 1, num - 4, num3 - 1, num - 4);
				e.Graphics.DrawLine(_pen, num2 - 1, num - 4, num2 + 1, num - 6);
				e.Graphics.DrawLine(_pen, num2 - 1, num - 4, num2 + 1, num - 2);
				e.Graphics.DrawLine(_pen, num3 - 1, num - 4, num3 - 3, num - 6);
				e.Graphics.DrawLine(_pen, num3 - 1, num - 4, num3 - 3, num - 2);
			}
		}
		SetResetRef val2 = (SetResetRef)((!(val is ICFCPin2)) ? val.SetReset : ((ICFCPin2)val).SetResetRef);
		string s = (int)val2 switch
		{
			1 => "S", 
			2 => "R", 
			3 => "REF", 
			_ => string.Empty, 
		};
		using Font font = new Font(base.Font.FontFamily, 7f * base.Font.Size / 10f);
		e.Graphics.DrawString(s, font, Brushes.Black, num3, num - 1, s_stringFormat);
	}

	public override GfxCell GetNeighborCell(GfxDirection direction, bool bAlternative)
	{
		//IL_0084: Unknown result type (might be due to invalid IL or missing references)
		//IL_008a: Invalid comparison between Unknown and I4
		//IL_009f: Unknown result type (might be due to invalid IL or missing references)
		//IL_00a7: Unknown result type (might be due to invalid IL or missing references)
		//IL_00ad: Invalid comparison between Unknown and I4
		ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
		ICFCPin val = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
		CFCBasicElementCell cFCBasicElementCell = (CFCBasicElementCell)base.Parent;
		CFCTextCell textCellForPinCell = cFCBasicElementCell.GetTextCellForPinCell(this);
		ICFCText val2 = (ICFCText)((textCellForPinCell != null) ? /*isinst with value type is only supported in some contexts*/: null);
		_ = ((ICFCItem)val).OwningList.Owner;
		switch (direction)
		{
		case GfxDirection.Left:
			if ((int)val.Direction == 1)
			{
				if (val2 != null && val2.Modifiable)
				{
					return textCellForPinCell;
				}
				return cFCBasicElementCell;
			}
			break;
		case GfxDirection.Right:
			if ((int)val.Direction == 0 || (int)val.Direction == 2)
			{
				if (val2 != null && val2.Modifiable)
				{
					return textCellForPinCell;
				}
				return cFCBasicElementCell;
			}
			break;
		case GfxDirection.Up:
		case GfxDirection.Down:
		{
			int num = ((ICFCItem)val).OwningList.IndexOf(((ICFCItem)val).Id);
			num = ((direction != GfxDirection.Up) ? (num + 1) : (num - 1));
			if (num >= 0 && num < ((ICFCItem)val).OwningList.Count)
			{
				return base.Adapter.GetCellForItem(((ICFCItem)val).OwningList[num].Id);
			}
			break;
		}
		}
		return null;
	}

	protected void DrawLineShadow(Graphics g, Point firstPoint, Point secondPoint)
	{
		Debug.Assert(g != null);
		Color baseColor = (_bIsCollisionDetected ? Common.SHADOW_COLLISION_COLOR : Common.SHADOW_COLOR);
		for (int i = 0; i < Common.SHADOW_WIDTH; i++)
		{
			using Pen pen = new Pen(Color.FromArgb(255 - 255 * i / Common.SHADOW_WIDTH, baseColor));
			g.DrawLine(pen, firstPoint.X, firstPoint.Y - Common.SHADOW_DISTANCE - i, secondPoint.X, secondPoint.Y - Common.SHADOW_DISTANCE - i);
			g.DrawLine(pen, firstPoint.X, firstPoint.Y + Common.SHADOW_DISTANCE + i, secondPoint.X, secondPoint.Y + Common.SHADOW_DISTANCE + i);
		}
	}

	internal void DrawPadLock(PaintEventArgs e)
	{
		//IL_004c: Unknown result type (might be due to invalid IL or missing references)
		OnPaintAboveCellLayer(e);
		Rectangle absoluteBounds = base.AbsoluteBounds;
		if (base.Selected)
		{
			ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
			ICFCPin val = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
			if (_imgPadLock != null && val != null)
			{
				if ((int)val.Direction == 0)
				{
					_rectPadLock = new Rectangle(absoluteBounds.Left - _imgPadLock.Size.Width + base.Adapter.GridSize / 2 - 2, absoluteBounds.Top - _imgPadLock.Height + 5, _imgPadLock.Width, _imgPadLock.Height);
				}
				else
				{
					_rectPadLock = new Rectangle(absoluteBounds.Right + _imgPadLock.Size.Width - base.Adapter.GridSize + 2, absoluteBounds.Top - _imgPadLock.Height + 5, _imgPadLock.Width, _imgPadLock.Height);
				}
				e.Graphics.DrawImage(_imgPadLock, _rectPadLock);
			}
		}
		else
		{
			_rectPadLock = Rectangle.Empty;
		}
		if (!(base.Control is CFCGfxEdControl))
		{
			return;
		}
		if (((CFCGfxEdControl)base.Control).PadLockRectangles.TryGetValue(base.ItemId, out var _))
		{
			if (!_rectPadLock.IsEmpty)
			{
				((CFCGfxEdControl)base.Control).PadLockRectangles[base.ItemId] = _rectPadLock;
			}
			else
			{
				((CFCGfxEdControl)base.Control).PadLockRectangles.Remove(base.ItemId);
			}
		}
		else if (!_rectPadLock.IsEmpty)
		{
			((CFCGfxEdControl)base.Control).PadLockRectangles.Add(base.ItemId, _rectPadLock);
		}
	}

	protected override void OnPaintBelowCellLayer(PaintEventArgs e)
	{
		//IL_00f0: Unknown result type (might be due to invalid IL or missing references)
		//IL_00f5: Unknown result type (might be due to invalid IL or missing references)
		//IL_00f7: Unknown result type (might be due to invalid IL or missing references)
		//IL_010a: Expected I4, but got Unknown
		base.OnPaintBelowCellLayer(e);
		ICFCItem obj = base.Adapter.Host.ImplementationObject.Find(base.ItemId);
		ICFCPin val = (ICFCPin)(object)((obj is ICFCPin) ? obj : null);
		Debug.Assert(val != null);
		bool flag = false;
		IList<ICFCConnection> associatedConnections = Common.GetAssociatedConnections(base.Adapter.Host.ImplementationObject, val);
		if (associatedConnections != null)
		{
			foreach (ICFCConnection item in associatedConnections)
			{
				GfxCell gfxCell = null;
				gfxCell = ((item.SourcePinId != base.ItemId) ? base.Adapter.GetCellForItem(item.SourcePinId) : base.Adapter.GetCellForItem(item.DestinationPinId));
				if (gfxCell != null && gfxCell.Selected)
				{
					flag = true;
					break;
				}
			}
		}
		if (base.Selected || flag || IsCollisionDetected)
		{
			Rectangle absoluteBounds = base.AbsoluteBounds;
			int y = (absoluteBounds.Top + absoluteBounds.Bottom) / 2;
			PinDirection direction = val.Direction;
			int x;
			int left;
			switch ((int)direction)
			{
			default:
				left = ((!_bPretendsToBeConnected) ? (absoluteBounds.Left + absoluteBounds.Width / 2) : (absoluteBounds.Left + absoluteBounds.Width / 2 + absoluteBounds.Width / 4));
				x = absoluteBounds.Right;
				x--;
				break;
			case 1:
				left = absoluteBounds.Left;
				x = ((!_bPretendsToBeConnected) ? (absoluteBounds.Left + absoluteBounds.Width / 2) : (absoluteBounds.Left + absoluteBounds.Width / 2 - absoluteBounds.Width / 4));
				left++;
				break;
			}
			DrawLineShadow(e.Graphics, new Point(left, y), new Point(x, y));
		}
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
