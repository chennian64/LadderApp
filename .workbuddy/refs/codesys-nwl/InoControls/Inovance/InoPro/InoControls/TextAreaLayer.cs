namespace Inovance.InoPro.InoControls;

public enum TextAreaLayer
{
	Lowest = int.MinValue,
	Background = -60,
	LineBackground = -50,
	BelowSelection = -40,
	Selection = -30,
	WrapGuide = -20,
	BelowMostExtensions = -10,
	Whitespace = -5,
	Default = 0,
	BlockHighlight = 100,
	Highest = int.MaxValue
}
