namespace Inovance.InoPro.InoControls;

public class DefaultPropertyFilter : IPropertyFilter
{
	private string _stCategory = "";

	public string SortByCategory
	{
		get
		{
			return _stCategory;
		}
		set
		{
			_stCategory = value;
		}
	}

	public PropertyFilterType Filter(IPropertyNode node)
	{
		if (_stCategory == "")
		{
			return PropertyFilterType.SHOW;
		}
		if (!string.IsNullOrEmpty(node.PropertyItem.Category))
		{
			char[] separator = new char[1] { '|' };
			string[] array = node.PropertyItem.Category.Split(separator);
			for (int i = 0; i < array.Length; i++)
			{
				if (array[i].Equals(_stCategory))
				{
					return PropertyFilterType.SHOW;
				}
			}
		}
		return PropertyFilterType.HIDE;
	}
}
