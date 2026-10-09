using System;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.SFCEditor;

public class SFCPropertyTextCell : SFCTextCell
{
	private string _stName;

	private Guid _attributeGuid;

	public string PropertyName
	{
		get
		{
			return _stName;
		}
		set
		{
			_stName = value;
		}
	}

	public Guid AttributeGuid
	{
		get
		{
			return _attributeGuid;
		}
		set
		{
			_attributeGuid = value;
		}
	}

	public override bool UserCanSelect => false;

	public override string FullText
	{
		get
		{
			if (_stName != null)
			{
				if (base.Text != null)
				{
					return $"{_stName}: {base.Text}";
				}
				return $"{_stName}:";
			}
			return base.Text;
		}
	}

	protected override bool CanHoover => false;

	public SFCPropertyTextCell(SFCGfxAdapter adapter)
		: base(adapter)
	{
	}

	public override GfxCell GetNeighborCell(GfxDirection direction, bool bAlternative)
	{
		return null;
	}
}
