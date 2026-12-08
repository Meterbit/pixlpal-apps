// The firmware's build settings that Busy Light's OAuth kit and providers read (sdkconfig). The account server
// refreshes Google's tokens with the secret it holds. This is its address while it runs on workers.dev, as the phone
// app's default (PXP_OAUTH_BROKER_URL) and My Training's: change all three when the final domain is chosen.
#pragma once
#define CONFIG_PXP_OAUTH_BROKER_URL "https://pixlpal-accounts.meterbit.workers.dev"
#define CONFIG_PXP_OAUTH_MICROSOFT_CLIENT_ID "2c3d7528-6d7e-4844-8deb-d6c8a448e2a0"
