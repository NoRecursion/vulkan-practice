#if defined(__INTELLISENSE__) || !defined(USE_CPP20_MODULES)
#define VULKAN_HPP_NO_STRUCT_CONSTRUCTORS
#include <vulkan/vulkan_raii.hpp>
#else
import vulkan_hpp;
#endif

#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>
#include "glfw_guard.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>
#include <iostream>
#include <stdexcept>
#include <cstdlib>
#include <map>

constexpr uint32_t WIDTH = 800;
constexpr uint32_t HEIGHT = 600;

const std::vector<char const*> validationLayers = {
    "VK_LAYER_KHRONOS_validation"
};

#ifdef NDEBUG
constexpr bool enableValidationLayers = false;
#else
constexpr bool enableValidationLayers = true;
#endif

class HelloTriangleApplication {
public:
	void run() {
		initWindow();
		initVulkan();
		mainLoop();
		cleanup();
	}

private:
	GlfwGuard glfwGuard;
	GLFWwindow *window = nullptr;
	vk::raii::Context context;
	vk::raii::Instance instance = nullptr;
	vk::raii::DebugUtilsMessengerEXT debugMessenger = nullptr;
	std::vector<const char*> requiredDeviceExtensions = {vk::KHRSwapchainExtensionName};
	vk::raii::PhysicalDevice physicalDevice = nullptr;
	vk::raii::Device device = nullptr;
	vk::raii::Queue graphicsQueue = nullptr;

	void initWindow() {
		glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
		glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
		window = glfwCreateWindow(WIDTH, HEIGHT, "Vulkan", nullptr, nullptr);
	}

	void createInstance(){
		constexpr vk::ApplicationInfo appInfo{
			.pApplicationName 	= "Hello Triangle",
			.applicationVersion	= VK_MAKE_VERSION( 1, 0, 0 ),
			.pEngineName		= "No Engine",
			.engineVersion 		= VK_MAKE_VERSION( 1, 0, 0 ),
			.apiVersion 		= vk::ApiVersion14
		};

		std::vector<char const*> requiredLayers;
		if (enableValidationLayers){
			requiredLayers.assign(validationLayers.begin(), validationLayers.end());
		}

		// Check if the required layers are supported by the Vulkan implementation.
		std::vector<vk::LayerProperties> layerProperties = context.enumerateInstanceLayerProperties();
		std::vector<char const*>::iterator unsupportedLayerIt = std::ranges::find_if(
			requiredLayers,
			[&layerProperties](char const* const &requiredLayer) {
				return std::ranges::none_of(
					layerProperties,
					[requiredLayer](vk::LayerProperties const &layerProperty) {
						return strcmp(layerProperty.layerName, requiredLayer) == 0; 
					}
				);

			}
		);

		if (unsupportedLayerIt != requiredLayers.end()){
			throw std::runtime_error("Required layer not supported: " + std::string(*unsupportedLayerIt));
		}


		// Get the required extensions.
		std::vector<char const*> requiredExtensions = getRequiredInstanceExtensions();

		// Check if the required extensions are supported by the Vulkan implementation.
		std::vector<vk::ExtensionProperties> extensionProperties = context.enumerateInstanceExtensionProperties();
		std::vector<char const*>::iterator unsupportedPropertyIt = std::ranges::find_if(
			requiredExtensions,
			[&extensionProperties](char const* const &requiredExtension) {
				return std::ranges::none_of(
					extensionProperties,
					[requiredExtension](vk::ExtensionProperties const &extensionProperty) { 
						return strcmp(extensionProperty.extensionName, requiredExtension) == 0; 
					}
				);
			}
		);

		if (unsupportedPropertyIt != requiredExtensions.end()){
			throw std::runtime_error("Required extension not supported: " + std::string(*unsupportedPropertyIt));
		}

		vk::InstanceCreateInfo createInfo{
			.pApplicationInfo        = &appInfo,
			.enabledLayerCount       = static_cast<uint32_t>(requiredLayers.size()),
			.ppEnabledLayerNames     = requiredLayers.data(),
			.enabledExtensionCount   = static_cast<uint32_t>(requiredExtensions.size()),
			.ppEnabledExtensionNames = requiredExtensions.data()};

		instance = vk::raii::Instance(context, createInfo);
	}

	std::vector<const char*> getRequiredInstanceExtensions(){
		uint32_t glfwExtensionCount = 0;
		const char** glfwExtensions = glfwGetRequiredInstanceExtensions(&glfwExtensionCount);

		std::vector extensions(glfwExtensions, glfwExtensions + glfwExtensionCount);

		if (enableValidationLayers){
        		extensions.push_back(vk::EXTDebugUtilsExtensionName);
		}

		return extensions;
	}

	static VKAPI_ATTR vk::Bool32 VKAPI_CALL debugCallback(
		vk::DebugUtilsMessageSeverityFlagBitsEXT       severity,
                vk::DebugUtilsMessageTypeFlagsEXT              type,
                const vk::DebugUtilsMessengerCallbackDataEXT * pCallbackData,
                void *                                         pUserData
	){
		if (
			severity == vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning ||
			severity == vk::DebugUtilsMessageSeverityFlagBitsEXT::eError
		){
			std::cerr << "validation layer: type " << to_string(type) << " msg: " << pCallbackData->pMessage << std::endl;
		}

		if (false) std::cout<<pUserData; //to supress unused var warnings

		return vk::False;
	}

	void initVulkan() {
		createInstance();
		setupDebugMessenger();
		pickPhysicalDevice();
		createLogicalDevice();
	}

	void createLogicalDevice(){
		std::vector<vk::QueueFamilyProperties> queueFamilyProperties = physicalDevice.getQueueFamilyProperties();

		auto graphicsQueueFamilyProperty = std::ranges::find_if(
			queueFamilyProperties,
			[](vk::QueueFamilyProperties const & qfp) { 
				return (qfp.queueFlags & vk::QueueFlagBits::eGraphics) != static_cast<vk::QueueFlags>(0); 
			}
		);

		uint32_t graphicsIndex = static_cast<uint32_t>(std::distance(queueFamilyProperties.begin(), graphicsQueueFamilyProperty));
		
		float queuePriority = 0.5f;
		vk::DeviceQueueCreateInfo deviceQueueCreateInfo { .queueFamilyIndex = graphicsIndex, .queueCount = 1, .pQueuePriorities = &queuePriority };
		// Create a chain of feature structures
		vk::StructureChain<
			vk::PhysicalDeviceFeatures2,
			vk::PhysicalDeviceVulkan11Features,
			vk::PhysicalDeviceVulkan13Features,
			vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT
		> featureChain = {
			{},                                    // vk::PhysicalDeviceFeatures2 (empty for now)
			{.shaderDrawParameters = true},        // Enable shader draw parameters from Vulkan 1.1
			{.dynamicRendering = true},            // Enable dynamic rendering from Vulkan 1.3
			{.extendedDynamicState = true}         // Enable extended dynamic state from the extension
		};
	
		vk::DeviceCreateInfo deviceCreateInfo{
			.pNext = &featureChain.get<vk::PhysicalDeviceFeatures2>(),
			.queueCreateInfoCount = 1,
			.pQueueCreateInfos = &deviceQueueCreateInfo,
			.enabledExtensionCount = static_cast<uint32_t>(requiredDeviceExtension.size()),
			.ppEnabledExtensionNames = requiredDeviceExtension.data()
		};

		device = vk::raii::Device(physicalDevice, deviceCreateInfo);
		graphicsQueue = vk::raii::Queue(device, graphicsIndex, 0);
	}

	bool isDeviceSuitable( vk::raii::PhysicalDevice const & physicalDevice ){
		// Check if the physicalDevice supports the Vulkan 1.3 API version
		bool supportsVulkan1_3 = physicalDevice.getProperties().apiVersion >= vk::ApiVersion13;

		// Check if any of the queue families support graphics operations
		std::vector<vk::QueueFamilyProperties> queueFamilies = physicalDevice.getQueueFamilyProperties();
		bool supportsGraphics = std::ranges::any_of(
			queueFamilies, 
			[]( vk::QueueFamilyProperties const & qfp ) { return !!( qfp.queueFlags & vk::QueueFlagBits::eGraphics ); } 
		);

		// Check if all required physicalDevice extensions are available
		std::vector<vk::ExtensionProperties> availableDeviceExtensions = physicalDevice.enumerateDeviceExtensionProperties();

		bool supportsAllRequiredExtensions =
		std::ranges::all_of(
			requiredDeviceExtensions,
			[&availableDeviceExtensions]( char const * const & requiredDeviceExtensions ){
				return std::ranges::any_of(
					availableDeviceExtensions,
					[requiredDeviceExtensions](vk::ExtensionProperties const & availableDeviceExtension){
						return strcmp( availableDeviceExtension.extensionName, requiredDeviceExtensions ) == 0;
					}
				);
			}
		);

		// Check if the physicalDevice supports the required features (shader draw parameters, dynamic rendering and extended dynamic state)
		auto features = physicalDevice.template getFeatures2<
			vk::PhysicalDeviceFeatures2,
			vk::PhysicalDeviceVulkan11Features,
			vk::PhysicalDeviceVulkan13Features,
			vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT
		>();

		bool supportsRequiredFeatures = 
			features.template get<vk::PhysicalDeviceVulkan11Features>().shaderDrawParameters &&
			features.template get<vk::PhysicalDeviceVulkan13Features>().dynamicRendering &&
			features.template get<vk::PhysicalDeviceExtendedDynamicStateFeaturesEXT>().extendedDynamicState;

		// Return true if the physicalDevice meets all the criteria
		return supportsVulkan1_3 && supportsGraphics && supportsAllRequiredExtensions && supportsRequiredFeatures;
	}

	void pickPhysicalDevice(){
		std::vector<vk::raii::PhysicalDevice> physicalDevices = instance.enumeratePhysicalDevices();
		std::vector<vk::raii::PhysicalDevice>::iterator const devIter = std::ranges::find_if( 
			physicalDevices,
			[this](vk::raii::PhysicalDevice const & physicalDevice ) {
				return isDeviceSuitable( physicalDevice ); 
			}
		);

		if ( devIter == physicalDevices.end() ){
			throw std::runtime_error( "failed to find a suitable GPU!" );
		}

		physicalDevice = *devIter;
	}
	
	void setupDebugMessenger(){
		if (!enableValidationLayers) return;

		vk::DebugUtilsMessageSeverityFlagsEXT severityFlags(
			vk::DebugUtilsMessageSeverityFlagBitsEXT::eWarning |
                	vk::DebugUtilsMessageSeverityFlagBitsEXT::eError
		);

		vk::DebugUtilsMessageTypeFlagsEXT     messageTypeFlags(
			vk::DebugUtilsMessageTypeFlagBitsEXT::eGeneral |
			vk::DebugUtilsMessageTypeFlagBitsEXT::ePerformance |
			vk::DebugUtilsMessageTypeFlagBitsEXT::eValidation
		);

		vk::DebugUtilsMessengerCreateInfoEXT debugUtilsMessengerCreateInfoEXT{
			.messageSeverity = severityFlags,
			.messageType     = messageTypeFlags,
			.pfnUserCallback = &debugCallback
		};

		debugMessenger = instance.createDebugUtilsMessengerEXT( debugUtilsMessengerCreateInfoEXT );
	}

	void mainLoop() {
		while (!glfwWindowShouldClose(window)) {
        		glfwPollEvents();
				if (glfwGetTime() > 1.0) glfwSetWindowShouldClose(window, GLFW_TRUE);
		}
	}

	void cleanup() {

	}
};

int main()
{
	try
	{
		HelloTriangleApplication app;
		app.run();
	}
	catch (const std::exception& e)
	{
		std::cerr << e.what() << std::endl;
		return EXIT_FAILURE;
	}

	std::cout << "Exit gracefully\n";
	return EXIT_SUCCESS;
}
