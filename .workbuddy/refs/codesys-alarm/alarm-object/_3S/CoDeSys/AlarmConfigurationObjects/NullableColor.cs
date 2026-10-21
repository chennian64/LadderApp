using System.Drawing;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{84255286-54EC-4629-81D9-97CE65442B29}")]
[StorageVersion("3.4.3.0")]
internal sealed class NullableColor : GenericObject2, INullableColor
{
	[DefaultSerialization("FontName")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private int _iColor;

	public Color Color
	{
		get
		{
			return Color.FromArgb(_iColor);
		}
		set
		{
			_iColor = value.ToArgb();
		}
	}
}
