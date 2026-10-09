using System;
using System.Drawing;

namespace Inovance.InoPro.InoControls;

internal class NamedColorItem : IColorItem
{
	private Color _color;

	private string _stCanonicalName;

	private string _stLocalizedName;

	public string CanonicalName => _stCanonicalName;

	public Color Color => _color;

	public string Name => _stLocalizedName;

	public NamedColorItem(object[] colorAndNames)
	{
		if (colorAndNames == null)
		{
			throw new ArgumentNullException("colorAndNames");
		}
		if (colorAndNames.Length < 3)
		{
			throw new ArgumentException("colorAndNames", "Unexpected size of describing array");
		}
		_color = NamedColorHelper.GetColor(colorAndNames);
		_stCanonicalName = NamedColorHelper.GetCanonicalName(colorAndNames);
		_stLocalizedName = NamedColorHelper.GetLocalizedName(colorAndNames);
	}
}
