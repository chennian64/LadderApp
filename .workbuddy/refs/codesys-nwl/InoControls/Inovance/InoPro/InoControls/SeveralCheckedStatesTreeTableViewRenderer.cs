using System;
using System.Drawing;
using _3S.CoDeSys.UtilitiesContrib;

namespace Inovance.InoPro.InoControls;

public class SeveralCheckedStatesTreeTableViewRenderer : SmallImageBasedTreeTableViewRenderer
{
	private static ITreeTableViewRenderer s_checkBox = new SeveralCheckedStatesTreeTableViewRenderer();

	private static readonly Image s_checkedGrayedImage = ResourceHelper.LoadBitmap(typeof(TreeTableView), "Inovance.InoPro.InoControls.Images.CheckedGrayed.bmp", Point.Empty);

	private static readonly Image s_checkedImage = ResourceHelper.LoadBitmap(typeof(TreeTableView), "Inovance.InoPro.InoControls.Images.Checked.bmp", Point.Empty);

	private static readonly Image s_checkedLightGrayedImage = ResourceHelper.LoadBitmap(typeof(TreeTableView), "Inovance.InoPro.InoControls.Images.CheckedLightGrayed.bmp", Point.Empty);

	private static readonly Image s_checkedRedImage = ResourceHelper.LoadBitmap(typeof(TreeTableView), "Inovance.InoPro.InoControls.Images.CheckedRed.bmp", Point.Empty);

	private static readonly Image s_checkedYellowImage = ResourceHelper.LoadBitmap(typeof(TreeTableView), "Inovance.InoPro.InoControls.Images.CheckedYellow.bmp", Point.Empty);

	private static readonly Image s_crossedGrayedImage = ResourceHelper.LoadBitmap(typeof(TreeTableView), "Inovance.InoPro.InoControls.Images.CrossedGrayed.bmp", Point.Empty);

	private static readonly Image s_crossedImage = ResourceHelper.LoadBitmap(typeof(TreeTableView), "Inovance.InoPro.InoControls.Images.Crossed.bmp", Point.Empty);

	private static readonly Image s_uncheckedGrayedImage = ResourceHelper.LoadBitmap(typeof(TreeTableView), "Inovance.InoPro.InoControls.Images.UncheckedGrayed.bmp", Point.Empty);

	private static readonly Image s_uncheckedImage = ResourceHelper.LoadBitmap(typeof(TreeTableView), "Inovance.InoPro.InoControls.Images.Unchecked.bmp", Point.Empty);

	public static ITreeTableViewRenderer CheckBox => s_checkBox;

	protected override Image GetImageByValue(object value)
	{
		return (SeveralCheckedStates)value switch
		{
			SeveralCheckedStates.Unchecked => s_uncheckedImage, 
			SeveralCheckedStates.UncheckedGrayed => s_uncheckedGrayedImage, 
			SeveralCheckedStates.Checked => s_checkedImage, 
			SeveralCheckedStates.CheckedGrayed => s_checkedGrayedImage, 
			SeveralCheckedStates.CheckedLightGrayed => s_checkedLightGrayedImage, 
			SeveralCheckedStates.CheckedRed => s_checkedRedImage, 
			SeveralCheckedStates.CheckedYellow => s_checkedYellowImage, 
			SeveralCheckedStates.Crossed => s_crossedImage, 
			SeveralCheckedStates.CrossedGrayed => s_crossedGrayedImage, 
			_ => throw new InvalidOperationException("Unsupported Checked State"), 
		};
	}

	public override int GetPreferredWidth(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		return s_checkedImage.Width;
	}

	protected override bool IsValidValue(object value)
	{
		return value is SeveralCheckedStates;
	}
}
