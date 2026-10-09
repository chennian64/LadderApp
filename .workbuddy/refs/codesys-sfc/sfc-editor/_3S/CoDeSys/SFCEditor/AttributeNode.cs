using System;

namespace _3S.CoDeSys.SFCEditor;

internal class AttributeNode : AbstractShowPropertyNode
{
	protected Guid _attributeGuid;

	protected bool _bShowName;

	protected bool _bShowNameModified;

	protected bool _bShowValue;

	protected bool _bShowValueModified;

	public override bool IsCategory => false;

	private bool ShowName
	{
		get
		{
			if (_bShowNameModified)
			{
				return _bShowName;
			}
			return OptionsHelper.GetShowPropertyName(Class, _attributeGuid);
		}
		set
		{
			_bShowName = value;
			_bShowNameModified = true;
		}
	}

	private bool ShowValue
	{
		get
		{
			if (_bShowValueModified)
			{
				return _bShowValue;
			}
			return OptionsHelper.GetShowPropertyValue(Class, _attributeGuid);
		}
		set
		{
			_bShowValue = value;
			_bShowValueModified = true;
		}
	}

	public AttributeNode(ShowPropertiesTreeModel model, AbstractShowPropertyNode parent, string stDisplayName, Guid attributeGuid)
		: base(model, parent, stDisplayName)
	{
		_attributeGuid = attributeGuid;
	}

	public override bool IsEditable(int nColumnIndex)
	{
		if (nColumnIndex == 1 || nColumnIndex == 2)
		{
			return true;
		}
		return false;
	}

	public override void Flush()
	{
		if (_bShowNameModified)
		{
			OptionsHelper.SetShowPropertyName(Class, _attributeGuid, _bShowName);
		}
		_bShowNameModified = false;
		if (_bShowValueModified)
		{
			OptionsHelper.SetShowPropertyValue(Class, _attributeGuid, _bShowValue);
		}
		_bShowValueModified = false;
	}

	public override object GetValue(int nColumnIndex)
	{
		return nColumnIndex switch
		{
			2 => new MyCheckBoxTreeTableViewCellData(ShowName, bHidden: false, IsCategory), 
			1 => new MyCheckBoxTreeTableViewCellData(ShowValue, bHidden: false, IsCategory), 
			_ => base.GetValue(nColumnIndex), 
		};
	}

	public override void SetValue(int nColumnIndex, object value)
	{
		bool flag = false;
		switch (nColumnIndex)
		{
		case 2:
			ShowName = (value as MyCheckBoxTreeTableViewCellData).Checked;
			flag = true;
			break;
		case 1:
			ShowValue = (value as MyCheckBoxTreeTableViewCellData).Checked;
			flag = true;
			break;
		}
		if (flag)
		{
			_model.RaiseChanged(this);
		}
		else
		{
			base.SetValue(nColumnIndex, value);
		}
	}
}
