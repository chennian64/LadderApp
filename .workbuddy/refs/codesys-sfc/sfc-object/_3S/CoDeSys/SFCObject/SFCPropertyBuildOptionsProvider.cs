#define DEBUG
using System.Diagnostics;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.SFCObject;

public class SFCPropertyBuildOptionsProvider : BuildOptionsProvider
{
	private IEditor _editor;

	private SFCProperty _property;

	private BuildControl _buildControl;

	public SFCProperty Property
	{
		set
		{
			_property = value;
		}
	}

	public override string LibTitle
	{
		get
		{
			return _property.LibTitle;
		}
		set
		{
			if (GetWriteCopy())
			{
				_property.LibTitle = value;
			}
		}
	}

	public override string LibCompany
	{
		get
		{
			return _property.LibCompany;
		}
		set
		{
			if (GetWriteCopy())
			{
				_property.LibCompany = value;
			}
		}
	}

	public override string LibVersion
	{
		get
		{
			return _property.LibVersion;
		}
		set
		{
			if (GetWriteCopy())
			{
				_property.LibVersion = value;
			}
		}
	}

	public override string LibNamespace
	{
		get
		{
			return _property.LibNamespace;
		}
		set
		{
			if (GetWriteCopy())
			{
				_property.LibNamespace = value;
			}
		}
	}

	public override bool CalcActiveTransOnly
	{
		get
		{
			return _property.CalcActiveTransOnly;
		}
		set
		{
			if (GetWriteCopy())
			{
				_property.CalcActiveTransOnly = value;
			}
		}
	}

	public SFCPropertyBuildOptionsProvider(IEditor editor, BuildControl buildControl)
	{
		_editor = editor;
		_buildControl = buildControl;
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
		_buildControl.Reload();
	}

	public void Invalidate()
	{
		Reload(null);
	}

	private bool GetWriteCopy()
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
}
