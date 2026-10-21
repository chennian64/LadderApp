using System.Drawing;
using _3S.CoDeSys.AlarmConfigurationEditors.Common;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.DetailViews;

internal static class DetailViewLayoutCommon
{
	private const int LABEL_WIDTH = 95;

	private const int COMBOBOX_WIDTH = 60;

	private const int FILLER_WIDTH = 15;

	private const int TEXTBOX_HEIGHT = 25;

	private const int RIGHT_MARGIN = 5;

	private static float s_fScaleFactorX;

	private static float s_fScaleFactorY;

	internal static int LabelWidth => ScaleHorizontally(95);

	internal static int ComboboxWidth => ScaleHorizontally(60);

	internal static int FillerWidth => ScaleHorizontally(15);

	internal static int TextboxHeight => ScaleVertically(25);

	static DetailViewLayoutCommon()
	{
		SizeF scalingFactors = ScalingMeasuringForm.ScalingFactors;
		s_fScaleFactorX = scalingFactors.Width;
		s_fScaleFactorY = scalingFactors.Height;
	}

	internal static int ScaleHorizontally(int iWidth)
	{
		return (int)((float)iWidth * s_fScaleFactorX);
	}

	private static int ScaleVertically(int iHeight)
	{
		return (int)((float)iHeight * s_fScaleFactorY);
	}

	internal static int GetAvailableWidth(int iWidthParentControl)
	{
		return iWidthParentControl - ScaleHorizontally(95) - ScaleHorizontally(5);
	}

	internal static int GetDigitalViewTextBoxWidth(int iAvailableWidth)
	{
		return (iAvailableWidth - ScaleHorizontally(60) - 2 * ScaleHorizontally(15)) / 2;
	}
}
