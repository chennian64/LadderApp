namespace Inovance.InoPro.InoControls;

public interface IPropertyFilter
{
	string SortByCategory { get; set; }

	PropertyFilterType Filter(IPropertyNode node);
}
