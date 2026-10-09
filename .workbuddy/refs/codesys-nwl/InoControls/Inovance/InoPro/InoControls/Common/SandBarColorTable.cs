using System.Drawing;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls.Common;

public class SandBarColorTable : ProfessionalColorTable
{
	private static readonly Color BUTTONCHECKEDGRADIENTBEGIN = Color.FromArgb(255, 231, 231, 239);

	private static readonly Color BUTTONCHECKEDGRADIENTEND = Color.FromArgb(255, 231, 231, 239);

	private static readonly Color BUTTONCHECKEDGRADIENTMIDDLE = Color.FromArgb(255, 231, 231, 239);

	private static readonly Color BUTTONCHECKEDHIGHLIGHT = Color.FromArgb(255, 231, 231, 239);

	private static readonly Color BUTTONCHECKEDHIGHLIGHTBORDER = Color.FromArgb(255, 49, 105, 198);

	private static readonly Color BUTTONPRESSEDBORDER = Color.FromArgb(255, 49, 105, 198);

	private static readonly Color BUTTONPRESSEDGRADIENTBEGIN = Color.FromArgb(255, 156, 182, 231);

	private static readonly Color BUTTONPRESSEDGRADIENTEND = Color.FromArgb(255, 156, 182, 231);

	private static readonly Color BUTTONPRESSEDGRADIENTMIDDLE = Color.FromArgb(255, 156, 182, 231);

	private static readonly Color BUTTONPRESSEDHIGHLIGHT = Color.FromArgb(255, 231, 231, 239);

	private static readonly Color BUTTONPRESSEDHIGHLIGHTBORDER = Color.FromArgb(255, 49, 105, 198);

	private static readonly Color BUTTONSELECTEDBORDER = Color.FromArgb(255, 49, 105, 198);

	private static readonly Color BUTTONSELECTEDGRADIENTBEGIN = Color.FromArgb(255, 198, 211, 239);

	private static readonly Color BUTTONSELECTEDGRADIENTEND = Color.FromArgb(255, 198, 211, 239);

	private static readonly Color BUTTONSELECTEDGRADIENTMIDDLE = Color.FromArgb(255, 198, 211, 239);

	private static readonly Color BUTTONSELECTEDHIGHLIGHT = Color.FromArgb(255, 49, 105, 198);

	private static readonly Color BUTTONSELECTEDHIGHLIGHTBORDER = Color.FromArgb(255, 49, 105, 198);

	private static readonly Color CHECKBACKGROUND = Color.FromArgb(255, 231, 231, 239);

	private static readonly Color CHECKPRESSEDBACKGROUND = Color.FromArgb(255, 231, 231, 239);

	private static readonly Color CHECKSELECTEDBACKGROUND = Color.FromArgb(255, 231, 231, 239);

	private static readonly Color GRIPDARK = Color.FromArgb(255, 198, 190, 181);

	private static readonly Color GRIPLIGHT = Color.FromArgb(255, 255, 255, 255);

	private static readonly Color IMAGEMARGINGRADIENTBEGIN = Color.FromArgb(255, 253, 253, 251);

	private static readonly Color IMAGEMARGINGRADIENTEND = Color.FromArgb(255, 190, 191, 168);

	private static readonly Color IMAGEMARGINGRADIENTMIDDLE = Color.FromArgb(255, 237, 237, 230);

	private static readonly Color IMAGEMARGINREVEALEDGRADIENTBEGIN = Color.FromArgb(255, 253, 253, 251);

	private static readonly Color IMAGEMARGINREVEALEDGRADIENTEND = Color.FromArgb(255, 253, 253, 251);

	private static readonly Color IMAGEMARGINREVEALEDGRADIENTMIDDLE = Color.FromArgb(255, 253, 253, 251);

	private static readonly Color MENUBORDER = Color.FromArgb(255, 124, 124, 148);

	private static readonly Color MENUITEMBORDER = Color.FromArgb(255, 75, 75, 111);

	private static readonly Color MENUITEMPRESSEDGRADIENTBEGIN = Color.FromArgb(255, 231, 231, 239);

	private static readonly Color MENUITEMPRESSEDGRADIENTEND = Color.FromArgb(255, 231, 231, 239);

	private static readonly Color MENUITEMPRESSEDGRADIENTMIDDLE = Color.FromArgb(255, 231, 231, 239);

	private static readonly Color MENUITEMSELECTED = Color.FromArgb(255, 198, 211, 239);

	private static readonly Color MENUITEMSELECTEDGRADIENTBEGIN = Color.FromArgb(255, 198, 211, 239);

	private static readonly Color MENUITEMSELECTEDGRADIENTEND = Color.FromArgb(255, 198, 211, 239);

	private static readonly Color MENUSTRIPGRADIENTBEGIN = Color.FromArgb(255, 232, 231, 215);

	private static readonly Color MENUSTRIPGRADIENTEND = Color.FromArgb(255, 232, 231, 215);

	private static readonly Color OVERFLOWBUTTONGRADIENTBEGIN = Color.FromArgb(255, 186, 185, 206);

	private static readonly Color OVERFLOWBUTTONGRADIENTEND = Color.FromArgb(255, 118, 116, 146);

	private static readonly Color OVERFLOWBUTTONGRADIENTMIDDLE = Color.FromArgb(255, 156, 155, 180);

	private static readonly Color RAFTINGCONTAINERGRADIENTBEGIN = Color.FromArgb(255, 215, 215, 229);

	private static readonly Color RAFTINGCONTAINERGRADIENTEND = Color.FromArgb(255, 243, 243, 247);

	private static readonly Color SEPARATORDARK = Color.FromArgb(255, 198, 195, 189);

	private static readonly Color SEPARATORLIGHT = Color.FromArgb(255, 255, 255, 255);

	private static readonly Color STATUSSTRIPGRADIENTBEGIN = Color.FromArgb(255, 232, 231, 215);

	private static readonly Color STATUSSTRIPGRADIENTEND = Color.FromArgb(255, 232, 231, 215);

	private static readonly Color TOOLSTRIPBORDER = Color.FromArgb(255, 124, 124, 148);

	private static readonly Color TOOLSTRIPCONTENTPANELGRADIENTBEGIN = Color.FromArgb(255, 253, 253, 251);

	private static readonly Color TOOLSTRIPCONTENTPANELGRADIENTEND = Color.FromArgb(255, 190, 191, 168);

	private static readonly Color TOOLSTRIPDROPDOWNBACKGROUND = Color.FromArgb(255, 253, 250, 255);

	private static readonly Color TOOLSTRIPGRADIENTBEGIN = Color.FromArgb(255, 253, 253, 251);

	private static readonly Color TOOLSTRIPGRADIENTEND = Color.FromArgb(255, 190, 191, 168);

	private static readonly Color TOOLSTRIPGRADIENTMIDDLE = Color.FromArgb(255, 237, 237, 230);

	private static readonly Color TOOLSTRIPPANELGRADIENTBEGIN = Color.FromArgb(255, 253, 253, 251);

	private static readonly Color TOOLSTRIPPANELGRADIENTEND = Color.FromArgb(255, 190, 191, 168);

	public override Color ButtonCheckedGradientBegin => BUTTONCHECKEDGRADIENTBEGIN;

	public override Color ButtonCheckedGradientEnd => BUTTONCHECKEDGRADIENTEND;

	public override Color ButtonCheckedGradientMiddle => BUTTONCHECKEDGRADIENTMIDDLE;

	public override Color ButtonCheckedHighlight => BUTTONCHECKEDHIGHLIGHT;

	public override Color ButtonCheckedHighlightBorder => BUTTONCHECKEDHIGHLIGHTBORDER;

	public override Color ButtonPressedBorder => BUTTONPRESSEDBORDER;

	public override Color ButtonPressedGradientBegin => BUTTONPRESSEDGRADIENTBEGIN;

	public override Color ButtonPressedGradientEnd => BUTTONPRESSEDGRADIENTEND;

	public override Color ButtonPressedGradientMiddle => BUTTONPRESSEDGRADIENTMIDDLE;

	public override Color ButtonPressedHighlight => BUTTONPRESSEDHIGHLIGHT;

	public override Color ButtonPressedHighlightBorder => BUTTONPRESSEDHIGHLIGHTBORDER;

	public override Color ButtonSelectedBorder => BUTTONSELECTEDBORDER;

	public override Color ButtonSelectedGradientBegin => BUTTONSELECTEDGRADIENTBEGIN;

	public override Color ButtonSelectedGradientEnd => BUTTONSELECTEDGRADIENTEND;

	public override Color ButtonSelectedGradientMiddle => BUTTONSELECTEDGRADIENTMIDDLE;

	public override Color ButtonSelectedHighlight => BUTTONSELECTEDHIGHLIGHT;

	public override Color ButtonSelectedHighlightBorder => BUTTONSELECTEDHIGHLIGHTBORDER;

	public override Color CheckBackground => CHECKBACKGROUND;

	public override Color CheckPressedBackground => CHECKPRESSEDBACKGROUND;

	public override Color CheckSelectedBackground => CHECKSELECTEDBACKGROUND;

	public override Color GripDark => GRIPDARK;

	public override Color GripLight => GRIPLIGHT;

	public override Color ImageMarginGradientBegin => IMAGEMARGINGRADIENTBEGIN;

	public override Color ImageMarginGradientEnd => IMAGEMARGINGRADIENTEND;

	public override Color ImageMarginGradientMiddle => IMAGEMARGINGRADIENTMIDDLE;

	public override Color ImageMarginRevealedGradientBegin => IMAGEMARGINREVEALEDGRADIENTBEGIN;

	public override Color ImageMarginRevealedGradientEnd => IMAGEMARGINREVEALEDGRADIENTEND;

	public override Color ImageMarginRevealedGradientMiddle => IMAGEMARGINREVEALEDGRADIENTMIDDLE;

	public override Color MenuBorder => MENUBORDER;

	public override Color MenuItemBorder => MENUITEMBORDER;

	public override Color MenuItemPressedGradientBegin => MENUITEMPRESSEDGRADIENTBEGIN;

	public override Color MenuItemPressedGradientEnd => MENUITEMPRESSEDGRADIENTEND;

	public override Color MenuItemPressedGradientMiddle => MENUITEMPRESSEDGRADIENTMIDDLE;

	public override Color MenuItemSelected => MENUITEMSELECTED;

	public override Color MenuItemSelectedGradientBegin => MENUITEMSELECTEDGRADIENTBEGIN;

	public override Color MenuItemSelectedGradientEnd => MENUITEMSELECTEDGRADIENTEND;

	public override Color MenuStripGradientBegin => MENUSTRIPGRADIENTBEGIN;

	public override Color MenuStripGradientEnd => MENUSTRIPGRADIENTEND;

	public override Color OverflowButtonGradientBegin => OVERFLOWBUTTONGRADIENTBEGIN;

	public override Color OverflowButtonGradientEnd => OVERFLOWBUTTONGRADIENTEND;

	public override Color OverflowButtonGradientMiddle => OVERFLOWBUTTONGRADIENTMIDDLE;

	public override Color RaftingContainerGradientBegin => RAFTINGCONTAINERGRADIENTBEGIN;

	public override Color RaftingContainerGradientEnd => RAFTINGCONTAINERGRADIENTEND;

	public override Color SeparatorDark => SEPARATORDARK;

	public override Color SeparatorLight => SEPARATORLIGHT;

	public override Color StatusStripGradientBegin => STATUSSTRIPGRADIENTBEGIN;

	public override Color StatusStripGradientEnd => STATUSSTRIPGRADIENTEND;

	public override Color ToolStripBorder => TOOLSTRIPBORDER;

	public override Color ToolStripContentPanelGradientBegin => TOOLSTRIPCONTENTPANELGRADIENTBEGIN;

	public override Color ToolStripContentPanelGradientEnd => TOOLSTRIPCONTENTPANELGRADIENTEND;

	public override Color ToolStripDropDownBackground => TOOLSTRIPDROPDOWNBACKGROUND;

	public override Color ToolStripGradientBegin => TOOLSTRIPGRADIENTBEGIN;

	public override Color ToolStripGradientEnd => TOOLSTRIPGRADIENTEND;

	public override Color ToolStripGradientMiddle => TOOLSTRIPGRADIENTMIDDLE;

	public override Color ToolStripPanelGradientBegin => TOOLSTRIPPANELGRADIENTBEGIN;

	public override Color ToolStripPanelGradientEnd => TOOLSTRIPPANELGRADIENTEND;

	public override bool Equals(object obj)
	{
		return base.Equals(obj);
	}

	public override int GetHashCode()
	{
		return base.GetHashCode();
	}

	public override string ToString()
	{
		return base.ToString();
	}
}
