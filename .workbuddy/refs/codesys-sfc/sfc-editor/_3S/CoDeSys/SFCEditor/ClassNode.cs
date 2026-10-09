using System.Drawing;

namespace _3S.CoDeSys.SFCEditor;

internal class ClassNode : AbstractShowPropertyNode
{
	protected string _stClass;

	protected Image _image;

	public override bool IsCategory => false;

	public override string Class => _stClass;

	public ClassNode(ShowPropertiesTreeModel model, AbstractShowPropertyNode parent, string stDisplayName, string stClass, Image image)
		: base(model, parent, stDisplayName)
	{
		_stClass = stClass;
		_image = image;
	}

	public override object GetValue(int nColumnIndex)
	{
		if (nColumnIndex == 0)
		{
			return new MyIconLabelTreeTableViewCellData(_image, _stDisplayName, IsCategory);
		}
		return base.GetValue(nColumnIndex);
	}
}
