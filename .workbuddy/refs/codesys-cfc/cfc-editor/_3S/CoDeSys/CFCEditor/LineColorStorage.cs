using System.ComponentModel;
using System.Drawing;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{07960969-99B7-4A18-9181-447147E32363}")]
[StorageVersion("3.5.3.40")]
internal class LineColorStorage : GenericObject2
{
	[DefaultSerialization("Type")]
	[StorageVersion("3.5.3.40")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private TypeClass _type;

	[DefaultSerialization("Color")]
	[StorageVersion("3.5.3.40")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string _color;

	public TypeClass Type
	{
		get
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			return _type;
		}
		set
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			//IL_0002: Unknown result type (might be due to invalid IL or missing references)
			_type = value;
		}
	}

	public Color Color
	{
		get
		{
			return (Color)TypeDescriptor.GetConverter(typeof(Color)).ConvertFromInvariantString(_color);
		}
		set
		{
			_color = TypeDescriptor.GetConverter(typeof(Color)).ConvertToInvariantString(value);
		}
	}

	public LineColorStorage()
	{
	}

	public LineColorStorage(TypeClass type, Color color)
	{
		//IL_0007: Unknown result type (might be due to invalid IL or missing references)
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		_type = type;
		_color = TypeDescriptor.GetConverter(typeof(Color)).ConvertToInvariantString(color);
	}
}
