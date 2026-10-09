using System.Drawing;

namespace Inovance.InoPro.InoControls;

internal class PanningInfo
{
	internal Point StartAutoScrollPosition { get; private set; }

	internal Point StartClickPoint { get; private set; }

	internal PanningInfo(Point startClickPoint, Point startAutoScrollPosition)
	{
		StartClickPoint = startClickPoint;
		StartAutoScrollPosition = startAutoScrollPosition;
	}
}
