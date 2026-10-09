#define DEBUG
using System.Diagnostics;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

public class SFCPropertiesFlagsProvider : FlagsProvider
{
	private IEditor _editor;

	private SFCProperty _property;

	private LList<PropertyFlagDefinition> _flags;

	private FlagsControl _flagsControl;

	public SFCProperty Property
	{
		set
		{
			_property = value;
			foreach (PropertyFlagDefinition flag in _flags)
			{
				flag.Property = _property;
			}
		}
	}

	public override int Count => _flags.Count;

	public override FlagDefinition this[int idx] => _flags[idx];

	public SFCPropertiesFlagsProvider(IEditor editor, FlagsControl flagsControl)
	{
		_editor = editor;
		_flagsControl = flagsControl;
		_flags = new LList<PropertyFlagDefinition>();
		_flags.Add(new PropertyFlagDefinition((Flags)1));
		_flags.Add(new PropertyFlagDefinition((Flags)2));
		_flags.Add(new PropertyFlagDefinition((Flags)5));
		_flags.Add(new PropertyFlagDefinition((Flags)0));
		_flags.Add(new PropertyFlagDefinition((Flags)7));
		_flags.Add(new PropertyFlagDefinition((Flags)8));
		_flags.Add(new PropertyFlagDefinition((Flags)3));
		_flags.Add(new PropertyFlagDefinition((Flags)4));
		_flags.Add(new PropertyFlagDefinition((Flags)6));
		_flags.Add(new PropertyFlagDefinition((Flags)9));
		_flags.Add(new PropertyFlagDefinition((Flags)10));
		_flags.Add(new PropertyFlagDefinition((Flags)11));
		if (Common.UseAnalyzationFeature)
		{
			_flags.Add(new PropertyFlagDefinition((Flags)13));
			_flags.Add(new PropertyFlagDefinition((Flags)14));
		}
	}

	public override bool GetWriteCopy()
	{
		IMetaObject objectToModify = _editor.GetObjectToModify();
		if (objectToModify != null)
		{
			SFCProperty sFCProperty = objectToModify.GetProperty(SFCProperty.Guid) as SFCProperty;
			Debug.Assert(sFCProperty != null);
			Property = sFCProperty;
		}
		else
		{
			Reload(null);
		}
		return objectToModify != null;
	}

	public void Invalidate()
	{
		IMetaObject objectToRead = _editor.GetObjectToRead();
		Debug.Assert(objectToRead != null);
		SFCProperty sFCProperty = objectToRead.GetProperty(SFCProperty.Guid) as SFCProperty;
		Debug.Assert(sFCProperty != null);
		Property = sFCProperty;
		_flagsControl.InvalidateModel();
	}

	public void Reload(SFCProperty prop)
	{
		if (prop == null)
		{
			IMetaObject objectToRead = _editor.GetObjectToRead();
			Debug.Assert(objectToRead != null);
			prop = objectToRead.GetProperty(SFCProperty.Guid) as SFCProperty;
			Debug.Assert(prop != null);
		}
		Property = prop;
		_flagsControl.Reload();
	}
}
