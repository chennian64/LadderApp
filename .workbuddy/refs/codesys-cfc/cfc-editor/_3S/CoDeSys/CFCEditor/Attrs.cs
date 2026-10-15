using System;
using System.Drawing;

namespace _3S.CoDeSys.CFCEditor;

internal abstract class Attrs
{
	internal static Font Font { get; set; }

	internal static event AttributsChangedEventHanlder AttributsChanged;

	static Attrs()
	{
		Update();
	}

	internal static void Update()
	{
		Font font = new Font(OptionsHelper.Font, OptionsHelper.FontSize);
		if (Font == null || (Font != null && font.ToString() != Font.ToString()))
		{
			Font = font;
			OnAttributsChanged(EventArgs.Empty);
		}
	}

	protected static void OnAttributsChanged(EventArgs e)
	{
		if (Attrs.AttributsChanged != null)
		{
			Attrs.AttributsChanged(new object(), e);
		}
	}
}
