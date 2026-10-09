namespace Inovance.InoPro.InoControls;

public interface IPropertyModelProvider
{
	IPropertyComparer PropertyComparer { get; }

	IPropertyFilter PropertyFilter { get; }

	IPropertyModel PropertyModel { get; }

	IPropertyNode[] PropertyRootNodes { get; }

	string ProviderName { get; }

	event PropertyModelEventHandler ChangedProperties;
}
