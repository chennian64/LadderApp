using System.Drawing;
using System.Drawing.Text;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Online;

namespace _3S.CoDeSys.SFCEditor;

public class SFCMonitoringTextCell : SFCMonitoringCell
{
	protected StringAlignment _alignment = StringAlignment.Center;

	protected StringFormat _format;

	public StringAlignment Alignment
	{
		get
		{
			return _alignment;
		}
		set
		{
			_alignment = value;
			_format = null;
			InitFormat();
		}
	}

	public override Rectangle DisplayRectangle => new Rectangle(Point.Empty, base.Size);

	public override Size PreferredSize
	{
		get
		{
			GfxEdControl control = base.Control;
			if (control != null)
			{
				InitFormat();
				using Graphics graphics = control.CreateGraphics();
				if (base.Adapter.PrintMode)
				{
					graphics.PageUnit = GraphicsUnit.Millimeter;
					graphics.PageScale = 0.1f;
				}
				Size result = graphics.MeasureString(FullText, base.Font, -1).ToSize();
				result.Width += 5;
				return result;
			}
			return base.Size;
		}
	}

	public override bool UserCanMove => false;

	public override bool UserCanResize => false;

	public override bool UserCanSelect => false;

	protected override bool CanHoover => false;

	protected string FullText
	{
		get
		{
			//IL_000b: Unknown result type (might be due to invalid IL or missing references)
			//IL_0010: Unknown result type (might be due to invalid IL or missing references)
			//IL_0011: Unknown result type (might be due to invalid IL or missing references)
			//IL_002a: Unknown result type (might be due to invalid IL or missing references)
			IOnlineVarRef onlineVarRef = base.OnlineVarRef;
			if (onlineVarRef != null)
			{
				VarRefState state = onlineVarRef.State;
				if ((int)state == 0)
				{
					return SFCGfxAdapter.ConverterToIec.GetLiteralText(onlineVarRef.Value, ((IType)onlineVarRef.Expression.Type).Class);
				}
			}
			return "???";
		}
	}

	public SFCMonitoringTextCell(SFCGfxAdapter adapter)
		: base(adapter)
	{
	}

	protected void InitFormat()
	{
		if (_format == null)
		{
			_format = new StringFormat(StringFormat.GenericDefault);
			_format.Alignment = _alignment;
			_format.HotkeyPrefix = HotkeyPrefix.None;
			_format.LineAlignment = StringAlignment.Center;
			_format.Trimming = StringTrimming.EllipsisCharacter;
			_format.FormatFlags |= StringFormatFlags.NoWrap;
		}
	}

	public override SFCTextCell GetInputAssistantTargetCell()
	{
		return null;
	}

	public override GfxCell GetNeighborCell(GfxDirection direction, bool bAlternative)
	{
		return null;
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		InitFormat();
		string fullText = FullText;
		Brush brush = null;
		if (base.Selected)
		{
			using (brush = new SolidBrush(SelectionFaceColor))
			{
				e.Graphics.FillRectangle(brush, base.AbsoluteBounds);
			}
		}
		using (brush = new SolidBrush(base.Selected ? base.SelectedDarkBackColor : (OnlineActive ? SFCGfxAdapter.FaceColor : base.ForeColor)))
		{
			e.Graphics.DrawString(fullText, base.Font, brush, base.AbsoluteBounds, _format);
		}
	}
}
