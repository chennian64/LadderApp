namespace _3S.CoDeSys.SFCObject;

public class OptionsBuildOptionsProvider : BuildOptionsProvider
{
	private string _stLibTitle;

	private string _stLibCompany;

	private string _stLibVersion;

	private string _stLibNamespace;

	private bool _bCalcActiveTransOnly;

	private bool _bLibTitleModified;

	private bool _bLibCompanyModified;

	private bool _bLibVersionModified;

	private bool _bLibNamespaceModified;

	private bool _bCalcActiveTransOnlyModified;

	public override string LibTitle
	{
		get
		{
			if (_bLibTitleModified)
			{
				return _stLibTitle;
			}
			return OptionsHelper.LibraryTitle;
		}
		set
		{
			_bLibTitleModified = true;
			_stLibTitle = value;
		}
	}

	public override string LibCompany
	{
		get
		{
			if (_bLibCompanyModified)
			{
				return _stLibCompany;
			}
			return OptionsHelper.LibraryCompany;
		}
		set
		{
			_bLibCompanyModified = true;
			_stLibCompany = value;
		}
	}

	public override string LibVersion
	{
		get
		{
			if (_bLibVersionModified)
			{
				return _stLibVersion;
			}
			return OptionsHelper.LibraryVersion;
		}
		set
		{
			_bLibVersionModified = true;
			_stLibVersion = value;
		}
	}

	public override string LibNamespace
	{
		get
		{
			if (_bLibNamespaceModified)
			{
				return _stLibNamespace;
			}
			return OptionsHelper.LibraryNamespace;
		}
		set
		{
			_bLibNamespaceModified = true;
			_stLibNamespace = value;
		}
	}

	public override bool CalcActiveTransOnly
	{
		get
		{
			if (_bCalcActiveTransOnlyModified)
			{
				return _bCalcActiveTransOnly;
			}
			return OptionsHelper.CalcActiveTransOnly;
		}
		set
		{
			_bCalcActiveTransOnlyModified = true;
			_bCalcActiveTransOnly = value;
		}
	}

	public void Flush()
	{
		if (_bLibTitleModified)
		{
			OptionsHelper.LibraryTitle = _stLibTitle;
		}
		if (_bLibCompanyModified)
		{
			OptionsHelper.LibraryCompany = _stLibCompany;
		}
		if (_bLibVersionModified)
		{
			OptionsHelper.LibraryVersion = _stLibVersion;
		}
		if (_bLibNamespaceModified)
		{
			OptionsHelper.LibraryNamespace = _stLibNamespace;
		}
		if (_bCalcActiveTransOnlyModified)
		{
			OptionsHelper.CalcActiveTransOnly = _bCalcActiveTransOnly;
		}
		_bLibTitleModified = false;
		_bLibCompanyModified = false;
		_bLibVersionModified = false;
		_bLibNamespaceModified = false;
		_bCalcActiveTransOnlyModified = false;
	}
}
