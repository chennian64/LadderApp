using System.Drawing;
using System.Windows.Forms;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLInformationCell : AbstractNWLCell
{
	private Icon _icon;

	private string _stHint;

	private bool _bOfferAutorepair;

	public Icon Icon
	{
		get
		{
			return _icon;
		}
		set
		{
			_icon = value;
		}
	}

	public string Hint
	{
		get
		{
			return _stHint;
		}
		set
		{
			_stHint = value;
		}
	}

	public bool OfferAutoRepair
	{
		get
		{
			return _bOfferAutorepair;
		}
		set
		{
			_bOfferAutorepair = value;
		}
	}

	public override Rectangle DisplayRectangle => new Rectangle(0, 0, base.Width, base.Height);

	public override Size PreferredSize => new Size(16, 16);

	public override bool UserCanMove => false;

	public override bool UserCanResize => false;

	public override bool UserCanSelect => false;

	public NWLInformationCell()
	{
	}

	public NWLInformationCell(long lItemId)
		: base(lItemId)
	{
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		base.OnPaintCellLayer(e);
		e.Graphics.DrawIcon(_icon, base.AbsoluteBounds);
	}
}
